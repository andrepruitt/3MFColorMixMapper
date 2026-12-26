// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Filament.cpp
 * @brief Read and validate filament properties and catalogs.
 * @date 2026-12-25
 *
 * @details Profiles keep their own spool details. A catalog update supplies choices without requiring
 *    a printer to remain linked to the catalog.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "Filament.hpp"
#include "Project.hpp"
#include <QFile>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QRegularExpression>
#include <stdexcept>
namespace ColorMapper
{
namespace Filament
{
//------------------------------------------------------------------------------
/**
 * @brief Reject oversized values and control characters in single-line fields.
 *
 * @details Validate user-facing labels before storing them in the catalog or displaying them in a
 *    tooltip.
 *
 * @param aValue Candidate JSON text field.
 *
 * @return True for a bounded string without control characters.
 */
//------------------------------------------------------------------------------
static bool clean(const QJsonValue &aValue)
{
   static const QRegularExpression tControls("[\\x00-\\x1f\\x7f]");
   return aValue.isString() && aValue.toString().size() <= MaxText && !aValue.toString().contains(tControls);
}

//------------------------------------------------------------------------------
/**
 * @brief Validate transmission distance in millimetres when supplied.
 *
 * @details Treat a missing measurement separately from a malformed numeric value.
 *
 * @param aValue Optional transmission distance in millimeters.
 *
 * @return True for an absent value or a supported positive distance.
 */
//------------------------------------------------------------------------------
static bool distance(const QJsonValue &aValue)
{
   return aValue.isUndefined() || (aValue.isDouble() && aValue.toDouble() > 0 && aValue.toDouble() <= 10000);
}

//------------------------------------------------------------------------------
/**
 * @brief Validate optional spool metadata, including slots hidden by the current tool count.
 *
 * @details Optional material data is indexed by physical slot, including temporarily hidden slots.
 *
 * @param aSlots Filament records keyed by one-based slot number.
 *
 * @return True when every supplied record has a valid slot and supported fields.
 */
//------------------------------------------------------------------------------
bool valid(const QJsonObject &aSlots)
{
   const QStringList tFields = {"brand", "product", "material", "name", "optics", "finish", "source", "id"};
   for (QJsonObject::const_iterator tIt = aSlots.begin(); tIt != aSlots.end(); ++tIt)
   {
      const int tId = tIt.key().toInt();
      if (tId < 1 || tId > Project::MaxTools || QString::number(tId) != tIt.key() || !tIt.value().isObject())
      {
         return false;
      }
      const QJsonObject tItem = tIt.value().toObject();
      for (const QString &tKey : tItem.keys())
      {
         if (tKey == "td"         ? !distance(tItem.value(tKey))
             : tKey == "eligible" ? !tItem.value(tKey).isBool()
                                  : !tFields.contains(tKey) || !clean(tItem.value(tKey)))
         {
            return false;
         }
      }
   }
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Validate the source, schema, timestamp and filament records before changing the local cache.
 *
 * @details Validate the catalog envelope before indexing individual records and checking their
 *    identifiers.
 *
 * @param aData Complete JSON snapshot in UTF-8.
 * @param aSource Expected identifier of the upstream catalog.
 *
 * @return Validated snapshot with its upstream revision date.
 * @throws std::runtime_error The snapshot does not pass catalog validation.
 */
//------------------------------------------------------------------------------
Catalog Catalog::parse(const QByteArray &aData, const QString &aSource)
{
   if (aData.size() > MaxBytes)
   {
      throw std::runtime_error("Catalog exceeds 16 MiB.");
   }
   const QJsonObject tRoot = QJsonDocument::fromJson(aData).object();
   const QJsonArray tEntries = tRoot.value("entries").toArray();
   Catalog tResult;
   tResult.mDate = QDateTime::fromString(tRoot.value("lastSynced").toString(), Qt::ISODate);
   if ((aSource != "openprinttag" && aSource != "hueforge") || tRoot.value("source").toString() != aSource ||
       tRoot.value("version").toInt() != 1 || !tResult.mDate.isValid() || tEntries.isEmpty() ||
       tEntries.size() > 100000 || tRoot.value("entryCount").toInt() != tEntries.size())
   {
      throw std::runtime_error("Invalid or incompatible catalog. Check the selected source and file.");
   }
   static const QRegularExpression tHex("^#[0-9a-fA-F]{6}$");
   QSet<QString> tIds;
   for (const QJsonValue &tValue : tEntries)
   {
      const QJsonObject tRow = tValue.toObject();
      for (const QString &tKey : QStringList{"brand", "name", "id", "material"})
      {
         if (!clean(tRow.value(tKey)) || tRow.value(tKey).toString().trimmed().isEmpty())
         {
            throw std::runtime_error("Missing or invalid catalog field.");
         }
      }
      const QString tId = tRow.value("id").toString();
      if (tIds.contains(tId) || !tHex.match(tRow.value("hex").toString()).hasMatch() || !distance(tRow.value("td")))
      {
         throw std::runtime_error("Invalid catalog color, transmission distance or duplicate identifier.");
      }
      tIds.insert(tId);
      tResult.mRows.append(tRow);
   }
   return tResult;
}

//------------------------------------------------------------------------------
/**
 * @brief Read a local catalog subject to the configured byte limit.
 *
 * @details The same parser checks installed data and candidate updates.
 *
 * @param aPath Local catalog filename.
 *
 * @return Raw bytes to pass to parse().
 * @throws std::runtime_error The file cannot be opened or exceeds the size limit.
 */
//------------------------------------------------------------------------------
QByteArray Catalog::read(const QString &aPath)
{
   QFile tFile(aPath);
   if (!tFile.open(QIODevice::ReadOnly) || tFile.size() > MaxBytes)
   {
      throw std::runtime_error("Cannot read catalog or file exceeds 16 MiB.");
   }
   return tFile.read(MaxBytes + 1);
}

//------------------------------------------------------------------------------
/**
 * @brief Replace a missing, damaged or older catalog only after validating the complete candidate.
 *
 * @details Check the candidate before replacing the local file so an interrupted write cannot remove
 *    the working copy.
 *
 * @param aPath Local catalog filename.
 * @param aSource Expected identifier of the upstream catalog.
 * @param aData Complete JSON snapshot in UTF-8.
 *
 * @return True after replacement, false if the cached version is already as recent.
 * @throws std::runtime_error The candidate is invalid or the atomic write fails.
 */
//------------------------------------------------------------------------------
bool Catalog::install(const QString &aPath, const QString &aSource, const QByteArray &aData)
{
   const Catalog tNew = parse(aData, aSource);
   if (QFile::exists(aPath))
   {
      QDateTime tDate;
      try
      {
         tDate = parse(read(aPath), aSource).mDate;
      }
      catch (const std::runtime_error &)
      { /* A validated download can repair a damaged local copy. */
      }
      if (tDate.isValid() && tDate >= tNew.mDate)
      {
         return false;
      }
   }
   // Stage the replacement separately until the complete write succeeds.
   QSaveFile tFile(aPath);
   if (!tFile.open(QIODevice::WriteOnly) || tFile.write(aData) != aData.size() || !tFile.commit())
   {
      throw std::runtime_error("Could not save the filament catalog.");
   }
   return true;
}
} // namespace Filament
} // namespace ColorMapper
// UNCLASSIFIED

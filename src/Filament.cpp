// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Filament.cpp */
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
 * @param aValue Candidate JSON text field.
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
 * @param aValue Optional transmission distance in millimeters.
 * @return True for an absent value or a supported positive distance.
 */
//------------------------------------------------------------------------------
static bool distance(const QJsonValue &aValue)
{
   return aValue.isUndefined() || (aValue.isDouble() && aValue.toDouble() > 0 && aValue.toDouble() <= 10000);
}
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
QByteArray Catalog::read(const QString &aPath)
{
   QFile tFile(aPath);
   if (!tFile.open(QIODevice::ReadOnly) || tFile.size() > MaxBytes)
   {
      throw std::runtime_error("Cannot read catalog or file exceeds 16 MiB.");
   }
   return tFile.read(MaxBytes + 1);
}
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

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/**
 * @file ProfileTransfer.cpp
 * @brief Validate a portable printer collection and stage its merge.
 *
 * Import checks names against two collections. Duplicate names inside the incoming file are rejected. A
 * collision with an existing local printer can reuse an identical record or allocate a new name. Keep
 * the result in a draft until all records have passed validation.
 */

#include "ProfileTransfer.hpp"

#include "Filament.hpp"
namespace ColorMapper
{
namespace ProfileTransfer
{
void require(bool aValid, const QString &aMessage)
{
   if (!aValid)
   {
      throw std::runtime_error(aMessage.toUtf8().constData());
   }
}

void write(const QString &aPath, const PrinterProfiles &aSource, bool aAll)
{
   PrinterProfiles tExport;
   if (aAll)
   {
      tExport = aSource;
   }
   else
   {
      tExport.mPrinters.append(aSource.mPrinters.at(aSource.mActive));
   }
   QJsonObject tRoot = QJsonObject::fromVariantMap(tExport.toVariantMap());
   tRoot.insert("format", "3MFColorMixMapper.PrinterProfiles");
   tRoot.insert("version", 1);
   const QByteArray tData = QJsonDocument(tRoot).toJson();
   require(tData.size() <= MaxBytes, "Export exceeds 8 MiB. Export individual profiles instead.");
   QSaveFile tFile(aPath);
   if (!tFile.open(QIODevice::WriteOnly) || tFile.write(tData) != tData.size() || !tFile.commit())
   {
      throw std::runtime_error(tFile.errorString().toUtf8().constData());
   }
}

PrinterProfile decode(const QJsonObject &aItem, int aNumber)
{
   const QString tError = QString("Invalid profile at position %1. ").arg(aNumber);
   PrinterProfile tEntry{aItem.value("name").toString().trimmed(), aItem.value("model").toString(),
                         aItem.value("count").toInt(), Palette(), aItem.value("targetId").toString()};
   require(!tEntry.mName.isEmpty() && tEntry.mName.size() <= 64 &&
               !tEntry.mName.contains(QRegularExpression("[\\x00-\\x1f]")),
           tError + "Check the name.");
   require(tEntry.mCount >= 1 && tEntry.mCount <= Project::MaxTools, tError + "Check the slot count.");
   bool tKnown = false;
   for (const PrinterPreset &tPreset : printerPresets())
   {
      if (tEntry.mPreset == tPreset.mKey && (tPreset.mCount == 0 || tPreset.mCount == tEntry.mCount))
      {
         tKnown = true;
      }
   }
   require(tKnown, tError + "Unknown or incompatible slot preset. Check the application version.");
   require(aItem.value("targetId").isString() &&
               (tEntry.mTargetId.isEmpty() || PrinterTarget::count(tEntry.mTargetId) == tEntry.mCount),
           tError + "Unknown or incompatible target printer or nozzle. Check the application version.");
   const int tMode = aItem.value("wipeTower").toInt(-1);
   if (aItem.contains("wipeTower"))
   {
      require(tMode >= 0 && tMode <= int(WipeTowerMode::Disabled), tError + "Invalid wipe tower option.");
      tEntry.mTowerMode = WipeTowerMode(tMode);
   }
   const QJsonArray tColors = aItem.value("colors").toArray();
   require(tColors.size() == Project::MaxTools, tError + "Missing stored colors.");
   const QRegularExpression tHex("^#[0-9a-fA-F]{6}$");
   for (int tI = 0; tI < tColors.size(); ++tI)
   {
      const QString tColor = tColors.at(tI).toString();
      require(tHex.match(tColor).hasMatch(), tError + QString("Invalid color in slot %1.").arg(tI + 1));
      tEntry.mColors[tI + 1] = QColor(tColor);
   }
   tEntry.mFilaments = aItem.value("filaments").toObject();
   require((!aItem.contains("filaments") || aItem.value("filaments").isObject()) && Filament::valid(tEntry.mFilaments),
           tError + "Invalid filament details.");
   return tEntry;
}

int merge(Import &aDraft, const PrinterProfile &aEntry, QMap<QString, int> &aNames)
{
   PrinterProfile tCopy = aEntry;
   int tNumber = 2;
   while (aNames.contains(tCopy.mName.toCaseFolded()))
   {
      const int tIndex = aNames.value(tCopy.mName.toCaseFolded());
      const PrinterProfile &tExisting = aDraft.mProfiles.mPrinters.at(tIndex);
      tCopy.mName = tExisting.mName;
      if (tCopy == tExisting)
      {
         ++aDraft.mSkipped;
         return tIndex;
      }
      const QString tSuffix = QString(" (%1)").arg(tNumber++);
      QString tBase = aEntry.mName.left(64 - tSuffix.size());
      if (!tBase.isEmpty() && tBase.at(tBase.size() - 1).isHighSurrogate())
      {
         tBase.chop(1);
      }
      tCopy.mName = tBase + tSuffix;
   }
   if (tCopy.mName != aEntry.mName)
   {
      ++aDraft.mRenamed;
   }
   const int tIndex = aDraft.mProfiles.mPrinters.size();
   aNames.insert(tCopy.mName.toCaseFolded(), tIndex);
   aDraft.mAdded.append(tCopy.mName);
   aDraft.mProfiles.mPrinters.append(tCopy);
   return tIndex;
}

Import read(const QString &aPath, const PrinterProfiles &aLocal)
{
   QFile tFile(aPath);
   if (!tFile.open(QIODevice::ReadOnly))
   {
      throw std::runtime_error(tFile.errorString().toUtf8().constData());
   }
   const QByteArray tData = tFile.read(MaxBytes + 1);
   require(tFile.error() == QFile::NoError && tData.size() <= MaxBytes,
           "Cannot read profile file or file exceeds 8 MiB.");
   const QJsonObject tRoot = QJsonDocument::fromJson(tData).object();
   const QString tFormat = tRoot.value("format").toString();
   // Accept version 1 files exported before the application rename.
   require((tFormat == "3MFColorMixMapper.PrinterProfiles" || tFormat == "IndxMapper.PrinterProfiles") &&
               tRoot.value("version").toInt() == 1,
           "Choose a supported 3MFColorMixMapper profile JSON file.");
   const QJsonArray tList = tRoot.value("printers").toArray();
   const int tActive = tRoot.value("active").toInt(-1);
   require(tActive >= 0 && tActive < tList.size(), "Missing profiles or invalid active profile.");
   Import tDraft;
   tDraft.mProfiles = aLocal;
   QMap<QString, int> tNames;
   for (int tI = 0; tI < aLocal.mPrinters.size(); ++tI)
   {
      tNames.insert(aLocal.mPrinters.at(tI).mName.toCaseFolded(), tI);
   }
   QSet<QString> tSeen;
   for (int tI = 0; tI < tList.size(); ++tI)
   {
      const PrinterProfile tEntry = decode(tList.at(tI).toObject(), tI + 1);
      const QString tKey = tEntry.mName.toCaseFolded();
      require(!tSeen.contains(tKey), "Duplicate profile names in import file.");
      tSeen.insert(tKey);
      const int tIndex = merge(tDraft, tEntry, tNames);
      if (tI == tActive)
      {
         // The imported active index refers to the incoming list. A duplicate
         // may have reused a local record at an entirely different position.
         tDraft.mPreferred = tIndex;
      }
   }
   return tDraft;
}
} // namespace ProfileTransfer
} // namespace ColorMapper

// UNCLASSIFIED

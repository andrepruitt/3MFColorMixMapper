#pragma once
#include "PrinterProfiles.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

/** Portable profile data only. Printer commands always come from the local catalog. */
namespace ProfileTransfer
{
const int MaxBytes = 8 * 1024 * 1024;

struct Import
{
  PrinterProfiles profiles;
  QStringList added;
  int skipped = 0;
  int renamed = 0;
  int preferred = -1;
};

inline void require(bool aValid, const QString &aMessage)
{
  if (!aValid)
    throw std::runtime_error(aMessage.toUtf8().constData());
}

inline void write(const QString &aPath, const PrinterProfiles &aSource, bool aAll)
{
  PrinterProfiles tExport;
  if (aAll)
    tExport = aSource;
  else
    tExport.printers.append(aSource.printers.at(aSource.active));
  QJsonObject tRoot = QJsonObject::fromVariantMap(tExport.toVariantMap());
  tRoot.insert("format","3MFColorMixMapper.PrinterProfiles");
  tRoot.insert("version",1);
  const QByteArray tData = QJsonDocument(tRoot).toJson();
  require(tData.size() <= MaxBytes,"Export exceeds 8 MiB. Export individual profiles instead.");
  QSaveFile tFile(aPath);
  if (!tFile.open(QIODevice::WriteOnly) || tFile.write(tData) != tData.size() || !tFile.commit())
    throw std::runtime_error(tFile.errorString().toUtf8().constData());
}

inline PrinterProfile decode(const QJsonObject &aItem, int aNumber)
{
  const QString tError = QString("Invalid profile at position %1. ").arg(aNumber);
  PrinterProfile tEntry{aItem.value("name").toString().trimmed(),aItem.value("model").toString(),
                        aItem.value("count").toInt(),Palette(),aItem.value("targetId").toString()};
  require(!tEntry.name.isEmpty() && tEntry.name.size() <= 64 &&
          !tEntry.name.contains(QRegularExpression("[\\x00-\\x1f]")),tError+"Check the name.");
  require(tEntry.count >= 1 && tEntry.count <= Project::MaxTools,tError+"Check the slot count.");
  bool tKnown = false;
  for (const PrinterPreset &tPreset : printerPresets())
    if (tEntry.preset == tPreset.key && (tPreset.count == 0 || tPreset.count == tEntry.count))
      tKnown = true;
  require(tKnown,tError+"Unknown or incompatible slot preset. Check the application version.");
  require(aItem.value("targetId").isString() &&
          (tEntry.targetId.isEmpty() || PrinterTarget::count(tEntry.targetId) == tEntry.count),
          tError+"Unknown or incompatible target printer or nozzle. Check the application version.");
  const QJsonArray tColors = aItem.value("colors").toArray();
  require(tColors.size() == Project::MaxTools,tError+"Missing stored colors.");
  const QRegularExpression tHex("^#[0-9a-fA-F]{6}$");
  for (int i = 0; i < tColors.size(); ++i)
  {
    const QString tColor = tColors.at(i).toString();
    require(tHex.match(tColor).hasMatch(),tError+QString("Invalid color in slot %1.").arg(i+1));
    tEntry.colors[i+1] = QColor(tColor);
  }
  return tEntry;
}

/** Resolve collisions deterministically, including a repeat import of renamed copies. */
inline int merge(Import &aDraft, const PrinterProfile &aEntry, QMap<QString,int> &aNames)
{
  PrinterProfile tCopy = aEntry;
  int tNumber = 2;
  while (aNames.contains(tCopy.name.toCaseFolded()))
  {
    const int tIndex = aNames.value(tCopy.name.toCaseFolded());
    const PrinterProfile &tExisting = aDraft.profiles.printers.at(tIndex);
    tCopy.name = tExisting.name;
    if (tCopy == tExisting)
    {
      ++aDraft.skipped;
      return tIndex;
    }
    const QString tSuffix = QString(" (%1)").arg(tNumber++);
    QString tBase = aEntry.name.left(64-tSuffix.size());
    if (!tBase.isEmpty() && tBase.at(tBase.size()-1).isHighSurrogate())
      tBase.chop(1);
    tCopy.name = tBase + tSuffix;
  }
  if (tCopy.name != aEntry.name)
    ++aDraft.renamed;
  const int tIndex = aDraft.profiles.printers.size();
  aNames.insert(tCopy.name.toCaseFolded(),tIndex);
  aDraft.added.append(tCopy.name);
  aDraft.profiles.printers.append(tCopy);
  return tIndex;
}

inline Import read(const QString &aPath, const PrinterProfiles &aLocal)
{
  QFile tFile(aPath);
  if (!tFile.open(QIODevice::ReadOnly))
    throw std::runtime_error(tFile.errorString().toUtf8().constData());
  const QByteArray tData = tFile.read(MaxBytes+1);
  require(tFile.error()==QFile::NoError && tData.size()<=MaxBytes,
          "Cannot read profile file or file exceeds 8 MiB.");
  const QJsonObject tRoot = QJsonDocument::fromJson(tData).object();
  const QString tFormat = tRoot.value("format").toString();
  // Accept version 1 files exported before the application rename.
  require((tFormat=="3MFColorMixMapper.PrinterProfiles" || tFormat=="IndxMapper.PrinterProfiles") &&
          tRoot.value("version").toInt()==1,"Choose a supported 3MFColorMixMapper profile JSON file.");
  const QJsonArray tList = tRoot.value("printers").toArray();
  const int tActive = tRoot.value("active").toInt(-1);
  require(tActive>=0 && tActive<tList.size(),"Missing profiles or invalid active profile.");
  Import tDraft;
  tDraft.profiles = aLocal;
  QMap<QString,int> tNames;
  for (int i = 0; i < aLocal.printers.size(); ++i)
    tNames.insert(aLocal.printers.at(i).name.toCaseFolded(),i);
  QSet<QString> tSeen;
  for (int i = 0; i < tList.size(); ++i)
  {
    const PrinterProfile tEntry = decode(tList.at(i).toObject(),i+1);
    const QString tKey = tEntry.name.toCaseFolded();
    require(!tSeen.contains(tKey),"Duplicate profile names in import file.");
    tSeen.insert(tKey);
    const int tIndex = merge(tDraft,tEntry,tNames);
    if (i == tActive)
      tDraft.preferred = tIndex;
  }
  return tDraft;
}
}

#pragma once
#include "Project.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <stdexcept>

/** Only packaged presets supply machine commands. Project strings are labels. */
namespace PrinterTarget
{
inline QJsonObject catalog()
{
  static const QJsonObject tCatalog = []() {
    QFile tFile(":/targets/profiles.json");
    if (!tFile.open(QIODevice::ReadOnly))
      return QJsonObject();
    return QJsonDocument::fromJson(tFile.readAll()).object();
  }();
  return tCatalog;
}

inline QJsonObject settings(const QString &aName)
{
  return catalog().value(aName).toObject().value("settings").toObject();
}

inline int count(const QString &aName)
{
  const QString tSizes = settings(aName).value("nozzle_diameter").toString();
  return tSizes.isEmpty() ? 0 : 1 + tSizes.count(',');
}

inline QString image(const QString &aName)
{
  return ":/targets/" + catalog().value(aName).toObject().value("icon").toString();
}

/** Resolve an imported preset for display only. Never change export settings here. */
inline QString originalPreset(const Project &aProject)
{
  const QJsonObject tCatalog = catalog();
  const QString tId = aProject.printerId.trimmed();
  if (tCatalog.contains(tId))
    return tId;
  QString tMatch;
  for (const QString &tName : tCatalog.keys())
  {
    if (tName.compare(tId,Qt::CaseInsensitive) == 0)
      return tName;
    const QJsonObject tMachine = settings(tName);
    if (aProject.printerModel.isEmpty() || tMachine.value("printer_model").toString().compare(
            aProject.printerModel,Qt::CaseInsensitive) != 0)
      continue;
    if (tMachine.value("printer_variant").toString().compare(
            aProject.printerVariant,Qt::CaseInsensitive) == 0)
      return tName;
    if (tMatch.isEmpty())
      tMatch = tName;
  }
  // A model without a known nozzle can still supply a photo.
  return tMatch;
}

/** Remove old machine options, including keys absent from the destination.
 * Keep mapped colors, part assignments and unrelated print and material options. */
inline QByteArray apply(const QByteArray &aData, const QString &aName, const Palette &aRack)
{
  if (aName.isEmpty())
    return aData;
  QJsonObject tMachine = settings(aName);
  if (tMachine.isEmpty() || count(aName) != aRack.size())
    throw std::runtime_error("Select a target printer matching the physical tool count.");
  QSet<QString> tKeys{"physical_printer_settings_id","printer_settings_id","printer_model",
                      "printer_variant","inherits","inherits_cummulative","extruder_colour",
                      "filament_colour","print_host","printhost_apikey","printhost_cafile"};
  const QJsonObject tCatalog = catalog();
  for (QJsonObject::const_iterator i = tCatalog.begin(); i != tCatalog.end(); ++i)
    for (const QString &tKey : settings(i.key()).keys())
      tKeys.insert(tKey);

  QStringList tLines;
  const QRegularExpression tOption("^\\s*;?\\s*([a-zA-Z0-9_]+)\\s*=");
  const QStringList tOriginal = QString::fromUtf8(aData).split('\n');
  for (const QString &tLine : tOriginal)
  {
    const QString tKey = tOption.match(tLine).captured(1);
    if (!tKeys.contains(tKey) && !tKey.startsWith("machine_") &&
        !tKey.startsWith("printhost_") && !tKey.startsWith("octoprint_") &&
        !tLine.trimmed().isEmpty())
      tLines.append(tLine);
  }
  QStringList tColors;
  for (int i = 1; i <= aRack.size(); ++i)
    tColors << aRack.value(i).name().toUpper();
  tMachine.insert("extruder_colour",tColors.join(';'));
  tMachine.insert("filament_colour",tColors.join(';'));
  for (QJsonObject::const_iterator i = tMachine.begin(); i != tMachine.end(); ++i)
    tLines << "; " + i.key() + " = " + i.value().toString();
  return (tLines.join('\n') + "\n").toUtf8();
}
}

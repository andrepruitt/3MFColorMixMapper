// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterTarget.cpp */

#include "PrinterTarget.hpp"

namespace ColorMapper
{
namespace PrinterTarget
{
QJsonObject catalog()
{
   static const QJsonObject tCatalog = []()
   {
      QFile tFile(":/targets/profiles.json");
      if (!tFile.open(QIODevice::ReadOnly))
      {
         return QJsonObject();
      }
      return QJsonDocument::fromJson(tFile.readAll()).object();
   }();
   return tCatalog;
}

QJsonObject settings(const QString &aName)
{
   return catalog().value(aName).toObject().value("settings").toObject();
}

int count(const QString &aName)
{
   const QString tSizes = settings(aName).value("nozzle_diameter").toString();
   return tSizes.isEmpty() ? 0 : 1 + tSizes.count(',');
}

QString image(const QString &aName)
{
   return ":/targets/" + catalog().value(aName).toObject().value("icon").toString();
}

QString originalPreset(const Project &aProject)
{
   const QJsonObject tCatalog = catalog();
   const QString tId = aProject.mPrinterId.trimmed();
   if (tCatalog.contains(tId))
   {
      return tId;
   }
   QString tMatch;
   for (const QString &tName : tCatalog.keys())
   {
      if (tName.compare(tId, Qt::CaseInsensitive) == 0)
      {
         return tName;
      }
      const QJsonObject tMachine = settings(tName);
      if (aProject.mPrinterModel.isEmpty() ||
          tMachine.value("printer_model").toString().compare(aProject.mPrinterModel, Qt::CaseInsensitive) != 0)
      {
         continue;
      }
      if (tMachine.value("printer_variant").toString().compare(aProject.mPrinterVariant, Qt::CaseInsensitive) == 0)
      {
         return tName;
      }
      if (tMatch.isEmpty())
      {
         tMatch = tName;
      }
   }
   // A model without a known nozzle can still supply a photo.
   return tMatch;
}

QByteArray apply(const QByteArray &aData, const QString &aName, const Palette &aRack)
{
   if (aName.isEmpty())
   {
      return aData;
   }
   QJsonObject tMachine = settings(aName);
   if (tMachine.isEmpty() || count(aName) != aRack.size())
   {
      throw std::runtime_error("Select a target printer matching the physical tool count.");
   }
   QSet<QString> tKeys{"physical_printer_settings_id",
                       "printer_settings_id",
                       "printer_model",
                       "printer_variant",
                       "inherits",
                       "inherits_cummulative",
                       "extruder_colour",
                       "filament_colour",
                       "print_host",
                       "printhost_apikey",
                       "printhost_cafile"};
   const QJsonObject tCatalog = catalog();
   for (QJsonObject::const_iterator tI = tCatalog.begin(); tI != tCatalog.end(); ++tI)
   {
      for (const QString &tKey : settings(tI.key()).keys())
      {
         tKeys.insert(tKey);
      }
   }

   QStringList tLines;
   const QRegularExpression tOption("^\\s*;?\\s*([a-zA-Z0-9_]+)\\s*=");
   const QStringList tOriginal = QString::fromUtf8(aData).split('\n');
   for (const QString &tLine : tOriginal)
   {
      const QString tKey = tOption.match(tLine).captured(1);
      if (!tKeys.contains(tKey) && !tKey.startsWith("machine_") && !tKey.startsWith("printhost_") &&
          !tKey.startsWith("octoprint_") && !tLine.trimmed().isEmpty())
      {
         tLines.append(tLine);
      }
   }
   QStringList tColors;
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      tColors << aRack.value(tI).name().toUpper();
   }
   tMachine.insert("extruder_colour", tColors.join(';'));
   tMachine.insert("filament_colour", tColors.join(';'));
   for (QJsonObject::const_iterator tI = tMachine.begin(); tI != tMachine.end(); ++tI)
   {
      tLines << "; " + tI.key() + " = " + tI.value().toString();
   }
   return (tLines.join('\n') + "\n").toUtf8();
}
} // namespace PrinterTarget
} // namespace ColorMapper

// UNCLASSIFIED

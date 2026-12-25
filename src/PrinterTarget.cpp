// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterTarget.cpp */

#include "PrinterTarget.hpp"
#include <cmath>

namespace ColorMapper
{
namespace PrinterTarget
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Resize the row-major tool-change table without shifting existing pairs.
 *
 * PrusaSlicer derives the number of rows from the square root of the entry
 * count, even on tool changers with custom purging turned off. A virtual
 * color resolves to physical spools before a change and needs no extra row.
 *
 * @param aOld Original comma-separated purge volumes in cubic millimeters.
 * @param aCount Number of physical slots on the destination printer.
 * @param aDefault Project purge volume for previously unconfigured pairs.
 * @return One row per physical source and one column per destination.
 */
//------------------------------------------------------------------------------
QString purgeTable(const QString &aOld, int aCount, double aDefault)
{
   const QStringList tCells = aOld.split(',');
   const int tSide = int(std::sqrt(double(tCells.size())));
   const bool tSquare = tSide * tSide == tCells.size();
   if (tSquare && tSide == aCount && !aOld.isEmpty())
   {
      return aOld;
   }

   // For new transitions use at least the largest configured purge volume.
   double tFallback = aDefault;
   for (const QString &tCell : tCells)
   {
      const double tValue = tCell.toDouble();
      if (std::isfinite(tValue))
      {
         tFallback = qMax(tFallback, tValue);
      }
   }
   const QString tFill = QString::number(tFallback > 0 ? tFallback : 140.);
   QStringList tRows;
   for (int tFrom = 0; tFrom < aCount; ++tFrom)
   {
      for (int tTo = 0; tTo < aCount; ++tTo)
      {
         QString tVolume = tFill;
         if (tSquare && tFrom < tSide && tTo < tSide)
         {
            tVolume = tCells.at(tFrom * tSide + tTo).trimmed();
         }
         tRows.append(tFrom == tTo ? QStringLiteral("0") : tVolume);
      }
   }
   return tRows.join(',');
}

//------------------------------------------------------------------------------
/**
 * @brief Reconcile wipe settings after applying the final printer preset.
 *
 * @param aData Global PrusaSlicer configuration, with or without a preset.
 * @param aCount Physical spool count, excluding ColorMix recipes.
 * @return Updated configuration retaining unrelated lines and line endings.
 */
//------------------------------------------------------------------------------
QByteArray wipeSettings(const QByteArray &aData, int aCount)
{
   if (aCount < 1 || (!aData.contains("wipe_tower") && !aData.contains("wiping_volumes_matrix")))
   {
      return aData;
   }
   const QRegularExpression tKey("^(\\s*;?\\s*(wipe_tower|wiping_volumes_matrix|multimaterial_purging)\\s*=\\s*)([^\\r\\n]*)");
   QStringList tLines = QString::fromUtf8(aData).split('\n');
   double tDefault = 0;
   bool tEnabled = false;
   QList<int> tMatrices;
   for (int tI = 0; tI < tLines.size(); ++tI)
   {
      const QRegularExpressionMatch tMatch = tKey.match(tLines.at(tI));
      const QString tName = tMatch.captured(2);
      if (tName == "wiping_volumes_matrix")
      {
         tMatrices.append(tI);
      }
      else if (tName == "multimaterial_purging")
      {
         tDefault = tMatch.captured(3).toDouble();
      }
      else if (tName == "wipe_tower")
      {
         tEnabled = tMatch.captured(3).toInt() == 1;
      }
   }
   for (int tIndex : tMatrices)
   {
      const QRegularExpressionMatch tMatch = tKey.match(tLines.at(tIndex));
      const QString tNew = purgeTable(tMatch.captured(3).trimmed(), aCount, tDefault);
      tLines[tIndex].replace(tMatch.capturedStart(3), tMatch.capturedLength(3), tNew);
   }
   if (tMatrices.isEmpty() && tEnabled)
   {
      tLines.prepend("; wiping_volumes_matrix = " + purgeTable(QString(), aCount, tDefault) +
                     (aData.contains("\r\n") ? "\r" : ""));
   }
   return tLines.join('\n').toUtf8();
}
} // namespace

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
      return wipeSettings(aData, aRack.size());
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
   return wipeSettings((tLines.join('\n') + "\n").toUtf8(), aRack.size());
}
} // namespace PrinterTarget
} // namespace ColorMapper

// UNCLASSIFIED

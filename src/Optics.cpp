// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Optics.cpp */
#include "Project.hpp"
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>

namespace ColorMapper
{
namespace
{
/** Convert a class or a fractional/percent opacity to a unit interval. */
double opacity(QString aValue)
{
   aValue = aValue.trimmed().toLower();
   if (aValue == "opaque")
   {
      return 1;
   }
   if (aValue == "semi-translucent" || aValue == "translucent" || aValue == "semi-transparent")
   {
      return .35;
   }
   if (aValue == "transparent" || aValue == "clear")
   {
      return 0;
   }
   const bool tPercent = aValue.endsWith('%');
   if (tPercent)
   {
      aValue.chop(1);
   }
   bool tValid = false;
   double tNumber = aValue.toDouble(&tValid);
   if (tPercent || tNumber > 1)
   {
      tNumber /= 100;
   }
   return tValid && tNumber >= 0 && tNumber <= 1 ? tNumber : -1;
}
} // namespace
void FilamentOptics::read(const QString &aKey, const QString &aValue)
{
   if (aKey == "layer_height")
   {
      const double tHeight = aValue.toDouble();
      if (tHeight >= .01 && tHeight <= 2)
      {
         mHeight = tHeight;
      }
      return;
   }
   const bool tOpacity = aKey == "filament_opacity";
   if (!tOpacity && aKey != "filament_transmission_distance" && aKey != "filament_td")
   {
      return;
   }
   const QStringList tList = aValue.split(QRegularExpression("[;,]"));
   for (int tIndex = 0; tIndex < tList.size() && tIndex < Project::MaxDestinations; ++tIndex)
   {
      const QString tText = QString(tList.at(tIndex)).remove('"').trimmed();
      if (tOpacity && opacity(tText) >= 0)
      {
         mOpacity[tIndex + 1] = opacity(tText);
      }
      const double tDistance = tText.toDouble();
      if (!tOpacity && tDistance > 0 && tDistance <= 10000)
      {
         mDistance[tIndex + 1] = tDistance;
      }
   }
}

OpticalWeights FilamentOptics::weights(const Palette &aRack, const QJsonObject &aDetails) const
{
   OpticalWeights tResult;
   const double tHeight = mHeight > 0 ? mHeight : .15;
   for (int tId : aRack.keys())
   {
      const QJsonObject tSlot = aDetails.value(QString::number(tId)).toObject();
      double tOpacity = opacity(tSlot.value("optics").toString());
      double tDistance = tSlot.value("td").toDouble();
      // Only borrow the author's data for a corresponding, unchanged spool.
      if (tOpacity < 0 && tDistance <= 0 && mColors.value(tId).isValid() && mColors.value(tId) == aRack.value(tId))
      {
         tOpacity = mOpacity.value(tId, -1);
         tDistance = mDistance.value(tId);
      }
      if (tOpacity < 0 && tDistance <= 0)
      {
         continue;
      }
      // Smooth, bounded visibility adjustment for thin layers. TD is a relative
      // penetration indicator, not a calibrated absorption coefficient.
      const double tClass = tOpacity >= 0 ? tOpacity - .5 : 0;
      const double tDepth = tDistance > 0 ? .5 - tDistance / (tDistance + 10 * tHeight) : 0;
      const double tSignal = (tClass + tDepth) / (tOpacity >= 0 && tDistance > 0 ? 2.0 : 1.0);
      tResult[tId] = 1.0 + .6 * tSignal * .15 / (tHeight + .15);
   }
   return tResult;
}
} // namespace ColorMapper
// UNCLASSIFIED

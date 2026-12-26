// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Optics.cpp
 * @brief Estimate relative filament visibility from project and spool data.
 * @date 2026-12-25
 *
 * @details The project supplies layer height and may also describe the author's spools. A printer
 *    profile describes the spools currently loaded. Missing measurements leave a spool neutral. The
 *    adjustment is a preview estimate and does not change the layer height or tool schedule in the
 *    file.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "Project.hpp"
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Convert a class or a fractional/percent opacity to a unit interval.
 *
 * @details Named opacity classes and numeric percentages are normalized to the same unit interval.
 *
 * @param aValue Class name, fraction or percentage from the profile or archive.
 *
 * @return Opacity from zero to one, or -1 for unrecognized input.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Read a layer height in millimeters or a positional list of optical hints.
 *
 * @details Empty fields retain their slot numbers.
 *
 * @param aKey Slicer setting name.
 * @param aValue Raw setting text, including empty list elements.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Preserve empty columns. For example, the third value in "1;;3" belongs
   // to tool 3 even though tool 2 has no measurement.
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

//------------------------------------------------------------------------------
/**
 * @brief Estimate relative color contributions for the loaded spools.
 *
 * @details Profile data takes precedence over matching project slots.
 *
 * @param aRack Colors keyed by one-based physical tool number.
 * @param aDetails Optional filament records keyed by decimal slot number.
 *
 * @return Relative multipliers by physical slot. An absent entry has weight 1.
 */
//------------------------------------------------------------------------------
OpticalWeights FilamentOptics::weights(const Palette &aRack, const QJsonObject &aDetails) const
{
   OpticalWeights tResult;
   // Use the same 0.15 mm assumption shown by the recipe editor when the
   // project does not supply a usable layer height.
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

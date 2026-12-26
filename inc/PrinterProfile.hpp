// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterProfile.hpp */

#ifndef COLORMAPPER_PRINTERPROFILE_HPP
#define COLORMAPPER_PRINTERPROFILE_HPP

#include "Project.hpp"
#include <QJsonObject>

namespace ColorMapper
{
struct PrinterProfile
{
   QString mName;
   QString mPreset;
   int mCount;
   Palette mColors; // Retain hidden slots separately on each printer.

   // The catalog ID identifies both the machine and its exact nozzle variant.
   // Empty means to follow the printer embedded in each incoming project.
   QString mTargetId;
   WipeTowerMode mTowerMode = WipeTowerMode::Automatic;
   QJsonObject mFilaments;

   //------------------------------------------------------------------------------
   /**
    * @brief Build a named printer with optional details for its spools.
    *
    * @param aName Profile display name.
    * @param aPreset Printer family preset key.
    * @param aCount Number of active physical slots.
    * @param aColors Palette keyed by tool number.
    * @param aTarget Printer and nozzle preset ID, empty to follow each project.
    */
   //------------------------------------------------------------------------------
   PrinterProfile(const QString &aName = QString(), const QString &aPreset = QString(), int aCount = 0,
                  const Palette &aColors = Palette(), const QString &aTarget = QString())
       : mName(aName), mPreset(aPreset), mCount(aCount), mColors(aColors), mTargetId(aTarget)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Compare persisted settings to detect changes before recording an edit.
    *
    * @param aOther Value to compare.
    * @return True when all persisted values agree.
    */
   //------------------------------------------------------------------------------
   bool operator==(const PrinterProfile &aOther) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the active physical slots in printer order.
    *
    * @return Physical filament colors keyed by one-based slot number.
    */
   //------------------------------------------------------------------------------
   Palette rack() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERPROFILE_HPP

// UNCLASSIFIED

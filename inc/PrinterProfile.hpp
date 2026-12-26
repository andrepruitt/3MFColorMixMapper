// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterProfile.hpp
 * @brief Declare the interface to store a named printer and its loaded materials.
 * @date 2026-12-25
 *
 * @details The active slot count limits the printable rack. Hidden spool entries survive temporary
 *    reductions in that count.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PRINTERPROFILE_HPP
#define COLORMAPPER_PRINTERPROFILE_HPP

#include "Project.hpp"
#include <QJsonObject>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Store a named printer and its loaded materials.
 *
 * @details Equality includes the wipe tower preference, nozzle identifier and optional material
 *    records so a settings-only edit participates in undo.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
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
    * @details The active slot count limits the printable rack. Hidden spool entries survive temporary
    *    reductions in that count.
    *
    * @param aName Profile display name.
    * @param aPreset Printer family preset key.
    * @param aCount Number of active physical slots.
    * @param aColors Palette keyed by tool number.
    * @param aTarget Printer and nozzle preset ID, empty to follow each project.
    *
    * @return No value is returned by a constructor.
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
    * @details History comparisons include hidden spool data, the target nozzle and the wipe tower
    *    preference.
    *
    * @param aOther Value to compare.
    *
    * @return True when all persisted values agree.
    */
   //------------------------------------------------------------------------------
   bool operator==(const PrinterProfile &aOther) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the active physical slots in printer order.
    *
    * @details The active count bounds this result without erasing stored colors for hidden tools.
    *
    * @param None.
    *
    * @return Physical filament colors keyed by one-based slot number.
    */
   //------------------------------------------------------------------------------
   Palette rack() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERPROFILE_HPP

// UNCLASSIFIED

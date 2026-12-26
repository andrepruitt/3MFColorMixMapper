// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterProfile.cpp
 * @brief Store a named printer and its loaded materials.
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

#include "PrinterProfile.hpp"

namespace ColorMapper
{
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
bool PrinterProfile::operator==(const PrinterProfile &aOther) const
{
   return mName == aOther.mName && mPreset == aOther.mPreset && mCount == aOther.mCount && mColors == aOther.mColors &&
          mTargetId == aOther.mTargetId && mTowerMode == aOther.mTowerMode &&
          mFilaments == aOther.mFilaments;
}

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
Palette PrinterProfile::rack() const
{
   Palette tActive;
   for (int tI = 1; tI <= mCount; ++tI)
   {
      tActive[tI] = mColors.value(tI);
   }
   return tActive;
}
} // namespace ColorMapper

// UNCLASSIFIED

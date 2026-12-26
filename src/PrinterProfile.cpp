// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterProfile.cpp */

#include "PrinterProfile.hpp"

namespace ColorMapper
{
bool PrinterProfile::operator==(const PrinterProfile &aOther) const
{
   return mName == aOther.mName && mPreset == aOther.mPreset && mCount == aOther.mCount && mColors == aOther.mColors &&
          mTargetId == aOther.mTargetId && mTowerMode == aOther.mTowerMode &&
          mFilaments == aOther.mFilaments;
}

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

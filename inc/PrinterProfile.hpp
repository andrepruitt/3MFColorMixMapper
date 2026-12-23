// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterProfile.hpp */

#ifndef COLORMAPPER_PRINTERPROFILE_HPP
#define COLORMAPPER_PRINTERPROFILE_HPP

#include "Project.hpp"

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

   /**
    * @param aOther Value to compare.
    * @return True when all persisted values agree.
    */
   bool operator==(const PrinterProfile &aOther) const;

   /**
    * @return Physical filament colors keyed by one-based slot number.
    */
   Palette rack() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERPROFILE_HPP

// UNCLASSIFIED

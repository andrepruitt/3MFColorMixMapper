// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file LoadProgress.hpp */

#ifndef COLORMAPPER_LOADPROGRESS_HPP
#define COLORMAPPER_LOADPROGRESS_HPP

#include <QString>

namespace ColorMapper
{
struct ObjSize;

/** Called on the file worker thread. Percentages are weighted by operation stage. */
class LoadProgress
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by LoadProgress.
    */
   //------------------------------------------------------------------------------
   virtual ~LoadProgress() = default;

   //------------------------------------------------------------------------------
   /**
    * @brief Report progress and honor any pending interruption.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    */
   //------------------------------------------------------------------------------
   virtual void report(int aPercent, const QString &aStage) = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Let an interactive loader choose one scale for the entire OBJ.
    *
    * @return Millimeters per coordinate unit. Headless callers retain the original scale.
    */
   //------------------------------------------------------------------------------
   virtual double objScale(const ObjSize &)
   {
      return 1;
   }
};
} // namespace ColorMapper

#endif // COLORMAPPER_LOADPROGRESS_HPP

// UNCLASSIFIED

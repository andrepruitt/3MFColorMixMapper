// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file LoadProgress.hpp
 * @brief Declare the interface to connect lengthy file operations to a progress receiver.
 * @date 2026-12-25
 *
 * @details The worker reports scaled stages and can pause for an OBJ size decision. Headless callers
 *    can supply their own receiver.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_LOADPROGRESS_HPP
#define COLORMAPPER_LOADPROGRESS_HPP

#include <QString>

namespace ColorMapper
{
struct ObjSize;

//------------------------------------------------------------------------------
/**
 * @brief Called on the file worker thread.
 *
 * @details Percentages are weighted by operation stage.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class LoadProgress
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by LoadProgress.
    *
    * @details A virtual destructor permits cleanup through a pointer to this interface.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   virtual ~LoadProgress() = default;

   //------------------------------------------------------------------------------
   /**
    * @brief Report progress and honor any pending interruption.
    *
    * @details Long operations can use the callback as a checkpoint for cooperative cancellation.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   virtual void report(int aPercent, const QString &aStage) = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Let an interactive loader choose one scale for the entire OBJ.
    *
    * @details The default receiver leaves model dimensions unchanged when no interactive editor is
    *    present.
    *
    * @param 1 Model dimensions and unit hint, unused by the default receiver.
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

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file BedPlacement.hpp
 * @brief Declare the interface to place a complete build on a rectangular printer bed.
 * @date 2026-12-25
 *
 * @details Only build instances move. Each instance receives the same XY offset in model units, while
 *    wipe tower coordinates stay in millimeters.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#ifndef COLORMAPPER_BEDPLACEMENT_HPP
#define COLORMAPPER_BEDPLACEMENT_HPP

#include "Project.hpp"
#include <QPointF>
#include <QXmlStreamReader>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief One rigid XY move for the complete build, computed before writing any ZIP entries.
 *
 * @details Only build instances move. Each instance receives the same XY offset in model units, while
 *    wipe tower coordinates stay in millimeters.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct BedPlacement
{
   QPointF mDelta;
   QPointF mTower;
   bool mMoveTower = false;
   WipeTowerMode mMode = WipeTowerMode::Automatic; // Unresolved means keep the file's setting.

   //------------------------------------------------------------------------------
   /**
    * @brief Plan an export against the selected printer's usable rectangle.
    *
    * @details Resolve the tower before computing free space. Convert the final offset back to the mesh
    *    unit only once.
    *
    * @param aProject Project supplying the original settings and selected target.
    *
    * @return Placement and wipe tower policy for this save.
    */
   //------------------------------------------------------------------------------
   static BedPlacement plan(const Project &aProject);

   //------------------------------------------------------------------------------
   /**
    * @brief Translate the last row of a build instance without changing its basis.
    *
    * @details Indices 9 and 10 contain the row-vector XY translation. Leave the nine basis
    *    coefficients and Z position untouched.
    *
    * @param aAttributes Build item attributes updated in place.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void translate(QXmlStreamAttributes &aAttributes) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Keep the legacy tower coordinates aligned with the separate XML record.
    *
    * @details Replace matching keys as a group to avoid conflicting settings from duplicate lines.
    *
    * @param aData Input bytes for this record or fixture.
    *
    * @return Slicer settings with the requested tower options applied.
    */
   //------------------------------------------------------------------------------
   QByteArray settings(const QByteArray &aData) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Read or replace the primary plate's tower coordinates.
    *
    * @details Edit only the primary bed record. Other beds keep their own positions.
    *
    * @param aData Input bytes for this record or fixture.
    * @param aProject Project receiving coordinates read from the original tower record.
    *
    * @return Original XML or the updated primary bed record.
    */
   //------------------------------------------------------------------------------
   QByteArray towerXml(const QByteArray &aData, Project &aProject) const;
};
} // namespace ColorMapper
#endif
// UNCLASSIFIED

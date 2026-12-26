// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file BedPlacement.hpp */
#ifndef COLORMAPPER_BEDPLACEMENT_HPP
#define COLORMAPPER_BEDPLACEMENT_HPP

#include "Project.hpp"
#include <QPointF>
#include <QXmlStreamReader>

namespace ColorMapper
{
/** One rigid XY move for the complete build, computed before writing any ZIP entries. */
struct BedPlacement
{
   QPointF mDelta;
   QPointF mTower;
   bool mMoveTower = false;
   WipeTowerMode mMode = WipeTowerMode::Automatic; // Unresolved means keep the file's setting.

   //------------------------------------------------------------------------------
   /** @brief Plan an export against the selected printer's usable rectangle. */
   //------------------------------------------------------------------------------
   static BedPlacement plan(const Project &aProject);

   //------------------------------------------------------------------------------
   /** @brief Translate the last row of a build instance without changing its basis. */
   //------------------------------------------------------------------------------
   void translate(QXmlStreamAttributes &aAttributes) const;

   //------------------------------------------------------------------------------
   /** @brief Keep the legacy tower coordinates aligned with the separate XML record. */
   //------------------------------------------------------------------------------
   QByteArray settings(const QByteArray &aData) const;

   //------------------------------------------------------------------------------
   /** @brief Read or replace the primary plate's tower coordinates. */
   //------------------------------------------------------------------------------
   QByteArray towerXml(const QByteArray &aData, Project &aProject) const;
};
} // namespace ColorMapper
#endif
// UNCLASSIFIED

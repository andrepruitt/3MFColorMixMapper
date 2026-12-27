// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ObjSize.hpp
 * @brief Declare the interface to interpret OBJ dimensions and suggested units.
 * @date 2026-12-25
 *
 * @details Wavefront coordinates can lack a unit declaration. Treat an inferred scale as a suggestion
 *    until the caller chooses physical dimensions.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#ifndef COLORMAPPER_OBJSIZE_HPP
#define COLORMAPPER_OBJSIZE_HPP

#include <QString>
#include <QVector3D>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Original bounds remain immutable so successive axis edits never compound rounding.
 *
 * @details Wavefront coordinates can lack a unit declaration. Treat an inferred scale as a suggestion
 *    until the caller chooses physical dimensions.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct ObjSize
{
   QVector3D mExtent;
   QString mDeclared;
   bool mYUp = false; // Rotate about X before constructing both the scene and the export mesh.

   //------------------------------------------------------------------------------
   /**
    * @brief Identify a unit declaration in a Wavefront comment.
    *
    * @details Recognize an explicit scale hint before consulting the model's extents.
    *
    * @param aComment Text including the leading hash.
    *
    * @return Unit symbol or an empty string when no known unit is declared.
    */
   //------------------------------------------------------------------------------
   static QString declaration(const QString &aComment);

   //------------------------------------------------------------------------------
   /**
    * @brief Prefer a file declaration over the small-model heuristic.
    *
    * @details The inferred unit is a starting choice that the user can override.
    *
    * @param None.
    *
    * @return Suggested source unit symbol.
    */
   //------------------------------------------------------------------------------
   QString suggested() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Convert a source unit into millimeters.
    *
    * @details All dimensions use millimeters as the common output unit.
    *
    * @param aUnit Unit symbol from the selector.
    *
    * @return Millimeters per source unit.
    */
   //------------------------------------------------------------------------------
   static double factor(const QString &aUnit);
};
}
#endif
// UNCLASSIFIED

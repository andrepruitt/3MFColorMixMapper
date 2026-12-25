// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ObjSize.hpp */
#ifndef COLORMAPPER_OBJSIZE_HPP
#define COLORMAPPER_OBJSIZE_HPP

#include <QString>
#include <QVector3D>

namespace ColorMapper
{
/** Original bounds remain immutable so successive axis edits never compound rounding. */
struct ObjSize
{
   QVector3D mExtent;
   QString mDeclared;

   //------------------------------------------------------------------------------
   /**
    * @brief Identify a unit declaration in a Wavefront comment.
    *
    * @param aComment Text including the leading hash.
    * @return Unit symbol or an empty string when no known unit is declared.
    */
   //------------------------------------------------------------------------------
   static QString declaration(const QString &aComment);

   //------------------------------------------------------------------------------
   /**
    * @brief Prefer a file declaration over the small-model heuristic.
    *
    * @return Suggested source unit symbol.
    */
   //------------------------------------------------------------------------------
   QString suggested() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Convert a source unit into millimeters.
    *
    * @param aUnit Unit symbol from the selector.
    * @return Millimeters per source unit.
    */
   //------------------------------------------------------------------------------
   static double factor(const QString &aUnit);
};
}
#endif
// UNCLASSIFIED

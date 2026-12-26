// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ObjSize.cpp
 * @brief Interpret OBJ dimensions and suggested units.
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
#include "ObjSize.hpp"
#include <QRegularExpression>

namespace ColorMapper
{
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
QString ObjSize::declaration(const QString &aComment)
{
   static const QRegularExpression tPattern(
       R"(^#\s*(?:(?:file|model|source|length)\s+)?units?(?:\s*[:=]\s*|\s+)(?:are\s+)?([a-z]+)\b)",
       QRegularExpression::CaseInsensitiveOption);
   QString tUnit = tPattern.match(aComment).captured(1).toLower();
   tUnit.replace("metre", "meter");
   if (tUnit == "mm" || tUnit == "millimeter" || tUnit == "millimeters")
   {
      return "mm";
   }
   if (tUnit == "cm" || tUnit == "centimeter" || tUnit == "centimeters")
   {
      return "cm";
   }
   if (tUnit == "m" || tUnit == "meter" || tUnit == "meters")
   {
      return "m";
   }
   if (tUnit == "in" || tUnit == "inch" || tUnit == "inches")
   {
      return "in";
   }
   if (tUnit == "ft" || tUnit == "foot" || tUnit == "feet")
   {
      return "ft";
   }
   return QString();
}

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
QString ObjSize::suggested() const
{
   if (!mDeclared.isEmpty())
   {
      return mDeclared;
   }
   const float tLongest = qMax(mExtent.x(), qMax(mExtent.y(), mExtent.z()));
   return tLongest > 0 && tLongest <= 1 ? "m" : "mm";
}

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
double ObjSize::factor(const QString &aUnit)
{
   if (aUnit == "m")
   {
      return 1000;
   }
   if (aUnit == "cm")
   {
      return 10;
   }
   if (aUnit == "in")
   {
      return 25.4;
   }
   return aUnit == "ft" ? 304.8 : 1;
}
}
// UNCLASSIFIED

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ObjSize.cpp */
#include "ObjSize.hpp"
#include <QRegularExpression>

namespace ColorMapper
{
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

QString ObjSize::suggested() const
{
   if (!mDeclared.isEmpty())
   {
      return mDeclared;
   }
   const float tLongest = qMax(mExtent.x(), qMax(mExtent.y(), mExtent.z()));
   return tLongest > 0 && tLongest <= 1 ? "m" : "mm";
}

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

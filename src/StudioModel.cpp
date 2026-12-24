// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file StudioModel.cpp */

#include "StudioModel.hpp"
#include "Validation.hpp"
#include <QDir>
#include <cmath>

namespace ColorMapper
{
namespace StudioImport
{
int number(const QString &aValue, int aMinimum)
{
   bool tOk = false;
   int tValue = aValue.toInt(&tOk);
   Validation::require(tOk && tValue >= aMinimum, "Invalid object, filament or vertex number.");
   return tValue;
}

float coordinate(const QString &aValue)
{
   bool tOk = false;
   float tValue = aValue.toFloat(&tOk);
   Validation::require(tOk && std::isfinite(tValue) && std::abs(tValue) < 1e9, "Invalid coordinate or transform.");
   return tValue;
}

QString field(const QDomElement &aElement, const QString &aKey)
{
   for (QDomElement tT = aElement.firstChildElement("metadata"); !tT.isNull(); tT = tT.nextSiblingElement("metadata"))
   {
      if (tT.attribute("key") == aKey)
      {
         return tT.attribute("value").trimmed();
      }
   }
   return aElement.attribute(aKey).trimmed();
}

Reference::Reference(const QString &aFile, const QXmlStreamAttributes &aAttr)
    : mFile(aFile), mId(number(aAttr.value("objectid").toString(), 1)),
      mTransform(aAttr.value("transform").toString().simplified())
{
   // Resolve production extension paths inside the archive only.
   for (const QXmlStreamAttribute &tAttr : aAttr)
   {
      if (tAttr.name() == QLatin1String("path"))
      {
         QString tPath = tAttr.value().toString().toLower();
         Validation::require(!tPath.contains(':') && !tPath.contains('\\'), "Unsupported component path.");
         if (tPath.startsWith('/'))
         {
            tPath.remove(0, 1);
         }
         else
         {
            tPath.prepend(aFile.left(aFile.lastIndexOf('/') + 1));
         }
         mFile = QDir::cleanPath(tPath);
         Validation::require(!mFile.startsWith("../") && mFile.endsWith(".model"), "Invalid component reference.");
      }
   }
   if (!mTransform.isEmpty())
   {
      const QStringList tValues = mTransform.split(' ');
      Validation::require(tValues.size() == 12, "Invalid 3MF transform.");
      for (int tI = 0; tI < 12; ++tI)
      {
         // The final three 3MF values are translation. Filling by columns puts
         // them in Qt’s fourth column and leaves the homogeneous row intact.
         mMatrix(tI % 3, tI / 3) = coordinate(tValues.at(tI));
      }
   }
}
Info::Info(QDomElement aNode)
{
   for (QDomElement tT = aNode.firstChildElement("metadata"); !tT.isNull(); tT = tT.nextSiblingElement("metadata"))
   {
      if (tT.attribute("key") == "name")
      {
         mName = tT.attribute("value");
      }
      if (tT.attribute("key") == "extruder")
      {
         mTool = number(tT.attribute("value"));
      }
   }
}
void metadata(QXmlStreamWriter &aWriter, const QString &aType, const QString &aKey, const QString &aValue)
{
   aWriter.writeEmptyElement("metadata");
   aWriter.writeAttribute("type", aType);
   aWriter.writeAttribute("key", aKey);
   aWriter.writeAttribute("value", aValue);
}

} // namespace StudioImport
} // namespace ColorMapper

// UNCLASSIFIED

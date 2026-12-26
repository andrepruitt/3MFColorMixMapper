// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file StudioModel.cpp
 * @brief Represent slicer resources, references and volume metadata.
 * @date 2026-12-25
 *
 * @details The converter keeps reusable object data separate from instance transforms and per-volume
 *    tool assignments.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "StudioModel.hpp"
#include "Validation.hpp"
#include <QDir>
#include <cmath>

namespace ColorMapper
{
namespace StudioImport
{
//------------------------------------------------------------------------------
/**
 * @brief Parse an unsigned object, vertex or filament ID.
 *
 * @details Reject malformed indices before resolving references into resource arrays.
 *
 * @param aValue XML attribute text.
 * @param aMinimum Smallest permitted value.
 *
 * @return Validated integer ID.
 * @throws std::runtime_error The value is malformed or below the minimum.
 */
//------------------------------------------------------------------------------
int number(const QString &aValue, int aMinimum)
{
   bool tOk = false;
   int tValue = aValue.toInt(&tOk);
   Validation::require(tOk && tValue >= aMinimum, "Invalid object, filament or vertex number.");
   return tValue;
}

//------------------------------------------------------------------------------
/**
 * @brief Validate a model or transform component.
 *
 * @details Limit input to values that can be represented safely during transformation.
 *
 * @param aValue XML numeric text.
 *
 * @return Finite coordinate within the model limits.
 * @throws std::runtime_error The value is malformed, nonfinite or outside the supported range.
 */
//------------------------------------------------------------------------------
float coordinate(const QString &aValue)
{
   bool tOk = false;
   float tValue = aValue.toFloat(&tOk);
   Validation::require(tOk && std::isfinite(tValue) && std::abs(tValue) < 1e9, "Invalid coordinate or transform.");
   return tValue;
}

//------------------------------------------------------------------------------
/**
 * @brief Read a metadata child with attribute fallback.
 *
 * @details Look up the requested metadata name independently of attribute ordering.
 *
 * @param aElement Element containing plate or object settings.
 * @param aKey Metadata name.
 *
 * @return Trimmed value or an empty string.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Resolve an archive-relative reference and optional affine transform.
 *
 * @details Resolve a relative object path in the context of the referencing model member.
 *
 * @param aFile Model containing the reference.
 * @param aAttr Component or item attributes.
 *
 * @return No value is returned by a constructor.
 * @throws std::runtime_error The reference or its transform fails validation.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Read object or volume metadata.
 *
 * @details The metadata record keeps object and part assignments distinct.
 *
 * @param aNode Settings element.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Write one PrusaSlicer object setting.
 *
 * @details Interpret metadata using the active object or volume context.
 *
 * @param aWriter Destination XML stream.
 * @param aType Object or volume scope.
 * @param aKey Setting name.
 * @param aValue Serialized setting.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

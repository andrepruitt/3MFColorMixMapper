// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file StudioModel.hpp */

#ifndef COLORMAPPER_STUDIOMODEL_HPP
#define COLORMAPPER_STUDIOMODEL_HPP

#include <QDomElement>
#include <QMatrix4x4>
#include <QXmlStreamWriter>

namespace ColorMapper
{
namespace StudioImport
{
//------------------------------------------------------------------------------
/**
 * @brief Parse an unsigned object, vertex or filament ID.
 *
 * @param aValue XML attribute text.
 * @param aMinimum Smallest permitted value.
 * @return Validated integer ID.
 * @throws std::runtime_error The value is malformed or below the minimum.
 */
//------------------------------------------------------------------------------
int number(const QString &aValue, int aMinimum = 0);

//------------------------------------------------------------------------------
/**
 * @brief Validate a model or transform component.
 *
 * @param aValue XML numeric text.
 * @return Finite coordinate within the model limits.
 * @throws std::runtime_error The value is malformed, nonfinite or outside the supported range.
 */
//------------------------------------------------------------------------------
float coordinate(const QString &aValue);

//------------------------------------------------------------------------------
/**
 * @brief Read a metadata child with attribute fallback.
 *
 * @param aElement Element containing plate or object settings.
 * @param aKey Metadata name.
 * @return Trimmed value or an empty string.
 */
//------------------------------------------------------------------------------
QString field(const QDomElement &aElement, const QString &aKey);
struct Reference
{
   QString mFile;
   int mId;
   QMatrix4x4 mMatrix;
   QString mTransform;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve an archive-relative reference and optional affine transform.
    *
    * @param aFile Model containing the reference.
    * @param aAttr Component or item attributes.
    * @throws std::runtime_error The reference or its transform fails validation.
    */
   //------------------------------------------------------------------------------
   Reference(const QString &aFile, const QXmlStreamAttributes &aAttr);
};
struct Triangle
{
   int mV[3];
   QString mPaint;
};
struct Object
{
   int mPid = 0, mIndex = 0, mTool = 0, mFirstPaint = 0;
   bool mUnpainted = false;
   QString mName;
   QVector<QVector3D> mPoints;
   QVector<Triangle> mTriangles;
   QVector<Reference> mChildren;
};
struct Info
{
   QString mName;
   int mTool = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Read object or volume metadata.
    *
    * @param aNode Settings element.
    */
   //------------------------------------------------------------------------------
   explicit Info(QDomElement aNode = QDomElement());
};
struct SettingsForObject
{
   Info mInfo;
   QMap<int, Info> mParts;
};
struct Volume
{
   const Object *mMesh;
   QMatrix4x4 mMatrix;
   QString mName;
   int mTool;
};

//------------------------------------------------------------------------------
/**
 * @brief Write one PrusaSlicer object setting.
 *
 * @param aWriter Destination XML stream.
 * @param aType Object or volume scope.
 * @param aKey Setting name.
 * @param aValue Serialized setting.
 */
//------------------------------------------------------------------------------
void metadata(QXmlStreamWriter &aWriter, const QString &aType, const QString &aKey, const QString &aValue);
} // namespace StudioImport
} // namespace ColorMapper

#endif // COLORMAPPER_STUDIOMODEL_HPP

// UNCLASSIFIED

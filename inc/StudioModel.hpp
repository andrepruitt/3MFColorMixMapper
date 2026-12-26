// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file StudioModel.hpp
 * @brief Declare the interface to represent slicer resources, references and volume metadata.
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
 * @details Reject malformed indices before resolving references into resource arrays.
 *
 * @param aValue XML attribute text.
 * @param aMinimum Smallest permitted value.
 *
 * @return Validated integer ID.
 * @throws std::runtime_error The value is malformed or below the minimum.
 */
//------------------------------------------------------------------------------
int number(const QString &aValue, int aMinimum = 0);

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
float coordinate(const QString &aValue);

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
QString field(const QDomElement &aElement, const QString &aKey);

//------------------------------------------------------------------------------
/**
 * @brief Link from a component or build item to an object and its placement.
 *
 * @details Object IDs are local to a model file. Resolve the file and ID together before
 *    applying this occurrence's transform.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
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
    * @details Resolve a relative object path in the context of the referencing model member.
    *
    * @param aFile Model containing the reference.
    * @param aAttr Component or item attributes.
    *
    * @return No value is returned by a constructor.
    * @throws std::runtime_error The reference or its transform fails validation.
    */
   //------------------------------------------------------------------------------
   Reference(const QString &aFile, const QXmlStreamAttributes &aAttr);
};

//------------------------------------------------------------------------------
/**
 * @brief Three indexed corners and their associated paint.
 *
 * @details Each index addresses the parent mesh's point array. Keep the paint string with the
 *    face so the assignment follows its original vertex order.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Triangle
{
   int mV[3];
   QString mPaint;
};

//------------------------------------------------------------------------------
/**
 * @brief Reusable mesh or assembly definition from a single model resource.
 *
 * @details Meshes store points and triangles directly. Assemblies instead refer to children,
 *    each with its own placement relative to this object.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Object
{
   int mPid = 0, mIndex = 0, mTool = 0, mFirstPaint = 0;
   bool mUnpainted = false;
   QString mName;
   QVector<QVector3D> mPoints;
   QVector<Triangle> mTriangles;
   QVector<Reference> mChildren;
};

//------------------------------------------------------------------------------
/**
 * @brief Slicer metadata attached to a model object.
 *
 * @details Object and part metadata use the same fields. A zero tool number leaves the
 *    assignment unspecified.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Info
{
   QString mName;
   int mTool = 0;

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
   explicit Info(QDomElement aNode = QDomElement());
};

//------------------------------------------------------------------------------
/**
 * @brief Object and volume settings indexed for later mesh conversion.
 *
 * @details Keep the object defaults separate from the part lookup so a part override cannot
 *    affect its siblings.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct SettingsForObject
{
   Info mInfo;
   QMap<int, Info> mParts;
};

//------------------------------------------------------------------------------
/**
 * @brief Section of a mesh with shared slicer metadata.
 *
 * @details Its triangle range connects model settings to the triangles written in the geometry member.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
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
void metadata(QXmlStreamWriter &aWriter, const QString &aType, const QString &aKey, const QString &aValue);
} // namespace StudioImport
} // namespace ColorMapper

#endif // COLORMAPPER_STUDIOMODEL_HPP

// UNCLASSIFIED

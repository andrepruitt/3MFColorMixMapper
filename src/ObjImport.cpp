// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ObjImport.cpp
 * @brief Convert Wavefront polygons and materials into painted geometry.
 * @date 2026-12-25
 *
 * @details One material change can occur in the middle of a closed shell. Keep those faces together
 *    and paint them, so the slicer need not repair open patches.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "MeshLimits.hpp"
#include "ObjImport.hpp"
#include "ObjSize.hpp"
#include "Validation.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QVector2D>
#include <cmath>
#include <stdexcept>

namespace ColorMapper
{
namespace StudioImport
{
namespace
{
using Validation::require;

//------------------------------------------------------------------------------
/**
 * @brief Pair of independent OBJ position and texture indices.
 *
 * @details A shared vertex may appear more than once with different UV coordinates along a texture
 *    seam.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Corner
{
   int mPoint;
   int mUv;
};

//------------------------------------------------------------------------------
/**
 * @brief Diffuse appearance and texture addressing for a named OBJ material.
 *
 * @details Scale and offset belong to the material map. Apply them before selecting the texture pixel.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Material
{
   QColor mDiffuse;
   QImage mImage;
   QVector2D mScale = QVector2D(1, 1);
   QVector2D mOffset;
   bool mClamp = false;
};

//------------------------------------------------------------------------------
/**
 * @brief Read a bounded logical line, including Wavefront continuation lines.
 *
 * @details Continuation records can span physical lines. Unit declarations can occur in comments.
 *
 * @param aFile Open input stream.
 * @param aUnits Optional destination for the first recognized unit comment.
 *
 * @return Logical record without ordinary comments.
 */
//------------------------------------------------------------------------------
QString line(QFile &aFile, QString *aUnits = nullptr)
{
   QByteArray tData;
   do
   {
      const QByteArray tNext = aFile.readLine(1048577);
      require(!tNext.isEmpty() && tData.size() + tNext.size() < 1048576, "Unreadable or excessive OBJ/MTL line.");
      tData += tNext.trimmed();
      if (!tData.endsWith('\\'))
      {
         break;
      }
      tData.chop(1);
      tData += ' ';
   } while (!aFile.atEnd());
   QString tText = QString::fromUtf8(tData).simplified();
   if (aUnits && aUnits->isEmpty() && tText.startsWith('#') && tText.size() < 512)
   {
      *aUnits = ObjSize::declaration(tText);
   }
   if (!tText.startsWith("#MRGB ", Qt::CaseInsensitive))
   {
      tText = tText.section('#', 0, 0).trimmed();
   }
   return tText;
}

//------------------------------------------------------------------------------
/**
 * @brief Parse a finite coordinate within the range of the preview.
 *
 * @details Check each numeric field before using it in geometry or color calculations.
 *
 * @param aText Input field or logical record.
 *
 * @return Validated floating-point value.
 */
//------------------------------------------------------------------------------
float scalar(const QString &aText)
{
   bool tOk = false;
   const float tValue = aText.toFloat(&tOk);
   require(tOk && std::isfinite(tValue) && std::abs(tValue) <= 1e8f, "Invalid OBJ coordinate.");
   return tValue;
}

//------------------------------------------------------------------------------
/**
 * @brief Convert normalized or byte RGB triplets to opaque filament colors.
 *
 * @details The color extension may express channels as fractions or byte values.
 *
 * @param aFields Tokenized input record.
 * @param aStart Index of the red component.
 *
 * @return Opaque RGB swatch.
 */
//------------------------------------------------------------------------------
QColor rgb(const QStringList &aFields, int aStart)
{
   float tValues[3];
   float tMax = 1;
   for (int tI = 0; tI < 3; ++tI)
   {
      const float tValue = scalar(aFields.value(aStart + tI));
      require(tValue >= 0 && tValue <= 255, "Invalid OBJ color.");
      tValues[tI] = tValue;
      if (tValue > 1)
      {
         tMax = 255;
      }
   }
   return QColor(qRound(255 * tValues[0] / tMax), qRound(255 * tValues[1] / tMax), qRound(255 * tValues[2] / tMax));
}

//------------------------------------------------------------------------------
/**
 * @brief Resolve positive and relative indices against the correct attribute list.
 *
 * @details Positive OBJ indices start at one and negative indices count back from the current list.
 *
 * @param aText Input field or logical record.
 * @param aCount Number of attributes defined so far.
 *
 * @return Zero-based index.
 */
//------------------------------------------------------------------------------
int indexOf(const QString &aText, int aCount)
{
   bool tOk = false;
   const int tId = aText.toInt(&tOk);
   require(tOk && tId && tId >= -aCount && tId <= aCount, "Invalid OBJ face index.");
   return tId > 0 ? tId - 1 : aCount + tId;
}

//------------------------------------------------------------------------------
/**
 * @brief Compute a signed area in the polygon's dominant projection.
 *
 * @details The sign identifies the local winding in the projected polygon.
 *
 * @param aA First corner.
 * @param aB Second corner.
 * @param aC Third corner.
 *
 * @return Twice the signed area.
 */
//------------------------------------------------------------------------------
double turn(const QVector2D &aA, const QVector2D &aB, const QVector2D &aC)
{
   return double(aB.x() - aA.x()) * (aC.y() - aA.y()) - double(aB.y() - aA.y()) * (aC.x() - aA.x());
}

//------------------------------------------------------------------------------
/**
 * @brief Test a candidate ear without cutting across a concave boundary.
 *
 * @details A candidate diagonal must leave the other polygon vertices outside the clipped triangle.
 *
 * @param aPoints Projected polygon in winding order.
 * @param aI First vertex of the candidate triangle.
 * @param aSign Orientation of the polygon.
 *
 * @return True when the triangle is safe to remove.
 */
//------------------------------------------------------------------------------
bool ear(const QVector<QVector2D> &aPoints, int aI, float aSign)
{
   const int tSize = aPoints.size();
   const int tNext = (aI + 1) % tSize, tLast = (aI + 2) % tSize;
   const QVector2D &tA = aPoints[aI], &tB = aPoints[tNext], &tC = aPoints[tLast];
   if (aSign * turn(tA, tB, tC) <= 0)
   {
      return false;
   }
   for (int tJ = 0; tJ < tSize; ++tJ)
   {
      if (tJ == aI || tJ == tNext || tJ == tLast)
      {
         continue;
      }
      const QVector2D &tP = aPoints[tJ];
      if (aSign * turn(tA, tB, tP) >= 0 && aSign * turn(tB, tC, tP) >= 0 && aSign * turn(tC, tA, tP) >= 0)
      {
         return false;
      }
   }
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Fold repeating UVs or clamp the final sample to the texture edge.
 *
 * @details Texture addressing can either clamp at the edge or wrap to the next repeat.
 *
 * @param aValue Transformed UV component.
 * @param aClamp Limit samples to the image boundary.
 *
 * @return Normalized texture coordinate.
 */
//------------------------------------------------------------------------------
float coord(float aValue, bool aClamp)
{
   return aClamp ? qBound(0.f, aValue, 1.f) : aValue - std::floor(aValue);
}

//------------------------------------------------------------------------------
/**
 * @brief Sample diffuse RGB with the texture origin at the lower left.
 *
 * @details A UV location belongs to a corner, even if that corner shares its position with another
 *    face.
 *
 * @param aMaterial Diffuse map and placement settings.
 * @param aUv Sample position in OBJ coordinates.
 *
 * @return Tinted pixel color.
 */
//------------------------------------------------------------------------------
QColor sample(const Material &aMaterial, const QVector2D &aUv)
{
   const QVector2D tPoint = aUv * aMaterial.mScale + aMaterial.mOffset;
   const QImage &tImage = aMaterial.mImage;
   const int tX = qMin(tImage.width() - 1, int(coord(tPoint.x(), aMaterial.mClamp) * tImage.width()));
   const int tY = qMin(tImage.height() - 1, int(coord(tPoint.y(), aMaterial.mClamp) * tImage.height()));
   const QColor tPixel(tImage.pixel(tX, tImage.height() - 1 - tY));
   const QColor tKd = aMaterial.mDiffuse.isValid() ? aMaterial.mDiffuse : QColor(Qt::white);
   return QColor((tPixel.red() * tKd.red() + 127) / 255, (tPixel.green() * tKd.green() + 127) / 255,
                 (tPixel.blue() * tKd.blue() + 127) / 255);
}

//------------------------------------------------------------------------------
/**
 * @brief Import state scoped to one OBJ and its companion files.
 *
 * @details Retain the canonical model directory to resolve relative filenames consistently across
 *    material libraries.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Reader
{
   Project &mProject;
   ObjSize mSize;
   QDir mRoot;
   QVector<QVector3D> mPoints;
   QVector<QColor> mRgb;
   QVector<QVector2D> mUv;
   QVector<ObjMesh> mMeshes;
   QHash<int, int> mLocal;
   QMap<QString, Material> mMaterials;
   QMap<QString, int> mNamed;
   QString mObject, mGroup, mActive;
   int mNormals = 0, mMasks = 0, mTriangles = 0, mLibraries = 0;
   qint64 mPixels = 0;
   bool mUnknown = false, mMissing = false, mSampled = false, mReduced = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Confine sidecar reads to regular files within the model directory.
    *
    * @details Resolve companion files relative to their referring asset.
    *
    * @param aDir Directory containing the referencing file.
    * @param aName Relative sidecar filename.
    *
    * @return Canonical path or an empty string.
    */
   //------------------------------------------------------------------------------
   QString local(const QDir &aDir, QString aName) const
   {
      aName.replace('\\', '/');
      if (aName.startsWith('"') && aName.endsWith('"'))
      {
         aName = aName.mid(1, aName.size() - 2);
      }
      if (aName.contains(':') || aName.startsWith('/') || aName.contains(QChar(0)))
      {
         return QString();
      }
      const QString tCandidate = QDir::cleanPath(aDir.absoluteFilePath(aName));
      if (mRoot.relativeFilePath(tCandidate).startsWith("../"))
      {
         return QString();
      }
      const QFileInfo tInfo(tCandidate);
      const QString tPath = tInfo.canonicalFilePath();
      if (tPath.isEmpty() || !tInfo.isFile())
      {
         return QString();
      }
      const QString tRelative = mRoot.relativeFilePath(tPath);
      return tRelative.startsWith("../") || QDir::isAbsolutePath(tRelative) ? QString() : tPath;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Decode common texture placement options before the filename.
    *
    * @details Skip supported texture options before interpreting the remaining text as a filename.
    *
    * @param aMat Active material record.
    * @param aWords Arguments following the record type.
    *
    * @return Texture filename or an empty string.
    */
   //------------------------------------------------------------------------------
   QString textureName(Material &aMat, QStringList aWords)
   {
      while (!aWords.isEmpty() && aWords.first().startsWith('-'))
      {
         const QString tKey = aWords.takeFirst().toLower();
         if (tKey == "-clamp" && !aWords.isEmpty())
         {
            aMat.mClamp = aWords.takeFirst().toLower() == "on";
         }
         else if (tKey == "-o" || tKey == "-s")
         {
            QVector2D &tVector = tKey == "-s" ? aMat.mScale : aMat.mOffset;
            for (int tI = 0; tI < 3 && !aWords.isEmpty(); ++tI)
            {
               bool tOk = false;
               const float tValue = aWords.first().toFloat(&tOk);
               if (!tOk || !std::isfinite(tValue) || std::abs(tValue) > 1e8)
               {
                  break;
               }
               aWords.removeFirst();
               if (tI < 2)
               {
                  tVector[tI] = tValue;
               }
            }
         }
         else
         {
            return QString();
         }
      }
      return aWords.join(" ");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Bound decoded memory across all diffuse maps in a project.
    *
    * @details Check image dimensions before decoding the pixel buffer.
    *
    * @param aMat Active material record.
    * @param aDir Directory containing the referencing file.
    * @param aText Input field or logical record.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void texture(Material &aMat, const QDir &aDir, const QString &aText)
   {
      const QString tPath = local(aDir, textureName(aMat, aText.split(' ')));
      aMat.mImage = QImage();
      if (tPath.isEmpty() || QFileInfo(tPath).size() > 128 * 1024 * 1024)
      {
         mMissing = true;
         return;
      }
      const QByteArray tFormat = QImageReader::imageFormat(tPath).toLower();
      if (tFormat == "png" || tFormat == "jpeg" || tFormat == "bmp")
      {
         QImageReader tReader(tPath, tFormat);
         const QSize tSize = tReader.size();
         const qint64 tCount = qint64(tSize.width()) * tSize.height();
         if (!tSize.isEmpty() && mPixels + tCount <= 32000000)
         {
            mPixels += tCount;
            aMat.mImage = tReader.read().convertToFormat(QImage::Format_RGB32);
         }
      }
      if (aMat.mImage.isNull())
      {
         mMissing = true;
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Load a material library relative to the OBJ and textures relative to the MTL.
    *
    * @details Keep material properties grouped by material name across successive directives.
    *
    * @param aPath Resolved material library path.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void library(const QString &aPath)
   {
      require(++mLibraries <= 64, "Too many OBJ material libraries.");
      QFile tFile(aPath);
      if (aPath.isEmpty() || !tFile.open(QIODevice::ReadOnly) || tFile.size() > 8388608)
      {
         mMissing = true;
         return;
      }
      Material *tMat = nullptr;
      while (!tFile.atEnd())
      {
         const QString tLine = line(tFile);
         const QString tKey = tLine.section(' ', 0, 0).toLower(), tValue = tLine.section(' ', 1);
         if (tKey == "newmtl")
         {
            require(mMaterials.size() < 65536, "Too many OBJ materials.");
            tMat = &mMaterials[tValue];
            *tMat = Material();
         }
         else if (tMat && tKey == "kd")
         {
            const QStringList tFields = tValue.split(' ');
            bool tNumeric = false;
            tFields.first().toFloat(&tNumeric);
            if (tNumeric && tFields.size() >= 3)
            {
               tMat->mDiffuse = rgb(tFields, 0);
            }
         }
         else if (tMat && tKey == "map_kd")
         {
            texture(*tMat, QFileInfo(aPath).dir(), tValue);
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Prefer a single path containing spaces before splitting multiple library names.
    *
    * @details A mesh may refer to more than one material library.
    *
    * @param aNames Library paths following mtllib.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void libraries(const QString &aNames)
   {
      const QString tPath = local(mRoot, aNames);
      if (!tPath.isEmpty())
      {
         library(tPath);
         return;
      }
      QRegularExpressionMatchIterator tMatches = QRegularExpression("\"[^\"]+\"|[^ ]+").globalMatch(aNames);
      while (tMatches.hasNext())
      {
         library(local(mRoot, tMatches.next().captured()));
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Read ZBrush mask and RGB blocks in global vertex order.
    *
    * @details Separate optional color data from the required geometry fields.
    *
    * @param aText Input field or logical record.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void masks(QString aText)
   {
      aText.remove(' ');
      require(aText.size() % 8 == 0, "Incomplete OBJ MRGB data.");
      // ZBrush stores mask and RGB together in eight hexadecimal characters per vertex.
      for (int tI = 0; tI < aText.size(); tI += 8)
      {
         bool tOk = false;
         const uint tValue = aText.mid(tI, 8).toUInt(&tOk, 16);
         require(tOk && mMasks < mRgb.size(), "Invalid OBJ MRGB data.");
         mRgb[mMasks++] = QColor::fromRgb(tValue & 0xffffff);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Preserve named materials as distinct source slots even with identical colors.
    *
    * @details Look up the active material before assigning a fallback swatch.
    *
    * @param aMat Active material record.
    *
    * @return One-based tool ID.
    */
   //------------------------------------------------------------------------------
   int named(const Material &aMat)
   {
      if (!mNamed.contains(mActive))
      {
         const int tTool = mNamed.size() + 1;
         require(tTool <= Project::MaxDestinations, "More than 255 used OBJ materials.");
         mNamed.insert(mActive, tTool);
         if (!mActive.isEmpty())
         {
            mProject.mMaterialNames[tTool] = mActive;
         }
         if (aMat.mDiffuse.isValid())
         {
            mProject.mColors[tTool] = aMat.mDiffuse;
         }
         else
         {
            mUnknown = true;
         }
      }
      return mNamed.value(mActive);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Use positive IDs for named tools and negative RGB keys until the palette is known.
    *
    * @details Material colors and per-corner samples feed the same downstream palette.
    *
    * @param aA First corner.
    * @param aB Second corner.
    * @param aC Third corner.
    *
    * @return Three source keys in face order.
    */
   //------------------------------------------------------------------------------
   ObjTools colors(const Corner &aA, const Corner &aB, const Corner &aC)
   {
      const Material tMat = mMaterials.value(mActive);
      const Corner tCorners[] = {aA, aB, aC};
      const bool tTexture = !tMat.mImage.isNull() && aA.mUv >= 0 && aB.mUv >= 0 && aC.mUv >= 0;
      if (!tTexture && !tMat.mImage.isNull())
      {
         mMissing = true;
      }
      ObjTools tTools;
      // Look up samples by corner so a vertex on a UV seam can have two different colors.
      for (int tI = 0; tI < 3; ++tI)
      {
         const Corner &tCorner = tCorners[tI];
         QColor tColor = mRgb[tCorner.mPoint];
         if (tTexture)
         {
            // Sample at each corner region's centroid, away from UV seams.
            const QVector2D tCenter = (mUv[aA.mUv] + mUv[aB.mUv] + mUv[aC.mUv]) / 3;
            tColor = sample(tMat, (mUv[tCorner.mUv] + tCenter) * 0.5f);
            mSampled = true;
         }
         tTools[tI] = tColor.isValid() ? -1 - int(tColor.rgb() & 0xffffff) : named(tMat);
      }
      return tTools;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Keep each original vertex shared within its object and group.
    *
    * @details Keep vertex positions indexed independently from texture coordinates.
    *
    * @param aId Global vertex index.
    *
    * @return Local mesh vertex index.
    */
   //------------------------------------------------------------------------------
   int vertex(int aId)
   {
      Object &tMesh = mMeshes.last().mObject;
      if (!mLocal.contains(aId))
      {
         mLocal.insert(aId, tMesh.mPoints.size());
         tMesh.mPoints.append(mPoints[aId]);
      }
      return mLocal.value(aId);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Add geometry and tool assignments in identical winding order.
    *
    * @details Preserve all three corner references during triangulation.
    *
    * @param aA First corner.
    * @param aB Second corner.
    * @param aC Third corner.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void triangle(const Corner &aA, const Corner &aB, const Corner &aC)
   {
      require(++mTriangles <= MeshLimits::Triangles, "More than six million OBJ triangles.");
      Triangle tFace = {{vertex(aA.mPoint), vertex(aB.mPoint), vertex(aC.mPoint)}, QString()};
      mMeshes.last().mObject.mTriangles.append(tFace);
      mMeshes.last().mTools.append(colors(aA, aB, aC));
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Project to the largest area plane and clip ears in original winding order.
    *
    * @details Project onto a suitable plane before testing winding and clipping ears from a concave
    *    face.
    *
    * @param aCorners Face corners reduced to the last triangle.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void polygon(QVector<Corner> &aCorners)
   {
      QVector3D tNormal;
      const QVector3D tOrigin = mPoints[aCorners.first().mPoint];
      for (int tI = 2; tI < aCorners.size(); ++tI)
      {
         tNormal += QVector3D::crossProduct(mPoints[aCorners[tI - 1].mPoint] - tOrigin,
                                            mPoints[aCorners[tI].mPoint] - tOrigin);
      }
      // Drop the dominant normal axis to preserve the largest projected area.
      int tAxis = 0;
      for (int tI = 1; tI < 3; ++tI)
      {
         if (std::abs(tNormal[tI]) > std::abs(tNormal[tAxis]))
         {
            tAxis = tI;
         }
      }
      const float tSign = tNormal[tAxis] > 0 ? 1 : -1;
      QVector<QVector2D> tPlane;
      for (const Corner &tCorner : aCorners)
      {
         const QVector3D &tP = mPoints[tCorner.mPoint];
         tPlane.append(QVector2D(tP[(tAxis + 1) % 3], tP[(tAxis + 2) % 3]));
      }
      // Clip one ear at a time and keep the remaining corner and projected lists aligned.
      while (aCorners.size() > 3)
      {
         const int tN = aCorners.size();
         int tI = 0;
         while (tI < tN && !ear(tPlane, tI, tSign))
         {
            ++tI;
         }
         require(tI < tN, "Cannot triangulate degenerate or crossing OBJ face.");
         triangle(aCorners[tI], aCorners[(tI + 1) % tN], aCorners[(tI + 2) % tN]);
         aCorners.removeAt((tI + 1) % tN);
         tPlane.removeAt((tI + 1) % tN);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Decode v, v/vt, v//vn and v/vt/vn face corners.
    *
    * @details Interpret indices at the point of the face declaration so relative references stay
    *    stable.
    *
    * @param aWords Arguments following the record type.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void face(const QStringList &aWords)
   {
      require(aWords.size() >= 3 && aWords.size() <= 1024, "Expected 3 to 1024 OBJ face corners.");
      QVector<Corner> tCorners;
      for (const QString &tWord : aWords)
      {
         const QStringList tIds = tWord.split('/');
         require(tIds.size() <= 3, "Invalid OBJ face.");
         if (!tIds.value(2).isEmpty())
         {
            indexOf(tIds[2], mNormals);
         }
         tCorners.append(
             Corner{indexOf(tIds[0], mPoints.size()), tIds.value(1).isEmpty() ? -1 : indexOf(tIds[1], mUv.size())});
      }
      // A closing copy of the first vertex does not describe another polygon corner.
      if (tCorners.size() > 3 && tCorners.first().mPoint == tCorners.last().mPoint)
      {
         tCorners.removeLast();
      }
      if (mLocal.isEmpty())
      {
         require(mMeshes.size() < 10000, "Too many OBJ parts.");
         mMeshes.append(ObjMesh());
         mMeshes.last().mObject.mName = mGroup.isEmpty()    ? mObject
                                        : mObject.isEmpty() ? mGroup
                                                            : mObject + " / " + mGroup;
      }
      if (tCorners.size() > 3)
      {
         polygon(tCorners);
      }
      triangle(tCorners[0], tCorners[1], tCorners[2]);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Dispatch one Wavefront record.
    *
    * @details Normals are regenerated from triangle winding. Dispatch the record by keyword while
    *    keeping the active object and material available to later faces.
    *
    * @param aLine Logical OBJ line.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void record(const QString &aLine)
   {
      const QString tKey = aLine.section(' ', 0, 0).toLower(), tValue = aLine.section(' ', 1);
      // Keep a color slot for every vertex so faces can use the original OBJ indices.
      if (tKey == "v")
      {
         const QStringList tFields = tValue.split(' ');
         require(mPoints.size() < MeshLimits::Vertices && tFields.size() >= 3, "Invalid or excessive OBJ vertices.");
         mPoints.append(QVector3D(scalar(tFields[0]), scalar(tFields[1]), scalar(tFields[2])));
         mRgb.append(tFields.size() >= 6 ? rgb(tFields, 3) : QColor());
      }
      else if (tKey == "vt")
      {
         require(mUv.size() < MeshLimits::Vertices, "Too many OBJ texture coordinates.");
         const QStringList tFields = tValue.split(' ');
         mUv.append(QVector2D(scalar(tFields.first()), scalar(tFields.value(1, "0"))));
      }
      else if (tKey == "vn")
      {
         ++mNormals;
      }
      else if (tKey == "f")
      {
         face(tValue.split(' '));
      }
      // Restart local vertex lookup at each part boundary while retaining global indices.
      else if (tKey == "o" || tKey == "g")
      {
         if (tKey == "o")
         {
            mObject = tValue;
            mGroup.clear();
         }
         else
         {
            mGroup = tValue;
         }
         mLocal.clear();
      }
      // Material selection persists across faces until the next usemtl directive.
      else if (tKey == "usemtl")
      {
         mActive = tValue;
      }
      else if (tKey == "mtllib")
      {
         libraries(tValue);
      }
      else if (tKey == "#mrgb")
      {
         masks(tValue);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Measure only referenced vertices and scale every part about the same origin.
    *
    * @details Apply one scale to all axes so physical sizing cannot distort the aspect ratio.
    *
    * @param aProgress Optional interactive import and cancellation handler.
    *
    * @return Physical bounding box for the status line.
    */
   //------------------------------------------------------------------------------
   QString sizeModel(LoadProgress *aProgress)
   {
      QVector3D tLow = mMeshes.first().mObject.mPoints.first(), tHigh = tLow;
      for (const ObjMesh &tMesh : mMeshes)
      {
         for (const QVector3D &tPoint : tMesh.mObject.mPoints)
         {
            for (int tAxis = 0; tAxis < 3; ++tAxis)
            {
               tLow[tAxis] = qMin(tLow[tAxis], tPoint[tAxis]);
               tHigh[tAxis] = qMax(tHigh[tAxis], tPoint[tAxis]);
            }
         }
      }
      mSize.mExtent = tHigh - tLow;
      require(!mSize.mExtent.isNull(), "OBJ has no measurable dimensions.");
      const double tScale = aProgress ? aProgress->objScale(mSize) : 1;
      require(std::isfinite(tScale) && tScale > 0, "Invalid OBJ scale.");
      if (tScale != 1 || mSize.mYUp)
      {
         for (ObjMesh &tMesh : mMeshes)
         {
            for (QVector3D &tPoint : tMesh.mObject.mPoints)
            {
               // A right-handed quarter turn preserves face winding. Move the
               // common lowest Y to the bed without shifting parts independently.
               if (mSize.mYUp)
               {
                  tPoint = QVector3D(tPoint.x(), -tPoint.z(), tPoint.y() - tLow.y());
               }
               tPoint *= float(tScale);
               require(tPoint.lengthSquared() < 1e18f, "Scaled OBJ coordinates exceed the preview range.");
            }
         }
      }
      QVector3D tMm = mSize.mExtent * float(tScale);
      if (mSize.mYUp)
      {
         tMm = QVector3D(tMm.x(), tMm.z(), tMm.y());
      }
      return QString("OBJ %1 × %2 × %3 mm.").arg(tMm.x(), 0, 'g', 7).arg(tMm.y(), 0, 'g', 7).arg(tMm.z(), 0, 'g', 7);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Keep exact sampled colors when possible.
    *
    * @details Otherwise pool nearby RGB samples. Reserve named material slots before reducing large
    *    texture palettes to a bounded set of colors.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void palette()
   {
      const int tFree = Project::MaxDestinations - mNamed.size();
      QSet<int> tKeys;
      for (const ObjMesh &tMesh : mMeshes)
      {
         for (const ObjTools &tFace : tMesh.mTools)
         {
            for (int tKey : tFace)
            {
               if (tKey < 0 && tKeys.size() <= tFree)
               {
                  tKeys.insert(tKey);
               }
            }
         }
      }
      if (tKeys.isEmpty())
      {
         return;
      }
      require(tFree > 0, "No OBJ tool slots left for vertex or texture colors.");
      mReduced = tKeys.size() > tFree;
      // Reserve named slots first. One bin per RGB cell guarantees a bounded
      // palette even for photographs with millions of unique pixels.
      const int tSteps = int(std::cbrt(double(tFree)) + 0.00001);
      QMap<int, int> tIds;
      QMap<int, std::array<qint64, 4>> tSums;
      for (ObjMesh &tMesh : mMeshes)
      {
         for (ObjTools &tFace : tMesh.mTools)
         {
            for (int &tKey : tFace)
            {
               if (tKey >= 0)
               {
                  continue;
               }
               const QColor tColor = QColor::fromRgb(-1 - tKey);
               const int tBin =
                   mReduced ? ((tColor.red() * tSteps / 256) * tSteps + tColor.green() * tSteps / 256) * tSteps +
                                  tColor.blue() * tSteps / 256
                            : tKey;
               if (!tIds.contains(tBin))
               {
                  tIds.insert(tBin, mNamed.size() + tIds.size() + 1);
               }
               tKey = tIds.value(tBin);
               std::array<qint64, 4> &tSum = tSums[tKey];
               tSum[0] += tColor.red();
               tSum[1] += tColor.green();
               tSum[2] += tColor.blue();
               ++tSum[3];
            }
         }
      }
      // Convert the accumulated samples into one representative swatch per occupied bin.
      for (int tId : tSums.keys())
      {
         const std::array<qint64, 4> &tSum = tSums[tId];
         mProject.mColors[tId] = QColor(tSum[0] / tSum[3], tSum[1] / tSum[3], tSum[2] / tSum[3]);
      }
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Bind the project and canonical directory for this import.
    *
    * @details The reader holds the file context needed by relative material and texture references.
    *
    * @param aProject Destination project.
    * @param aRoot Directory containing the OBJ.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   Reader(Project &aProject, const QDir &aRoot) : mProject(aProject), mRoot(aRoot)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Read the mesh with line-specific diagnostics and progress feedback.
    *
    * @details Accumulate faces first, then resolve physical sizing and the final set of source
    *    swatches.
    *
    * @param aFile Open input stream.
    * @param aProgress Optional progress receiver.
    *
    * @return Meshes with resolved source tools.
    */
   //------------------------------------------------------------------------------
   QVector<ObjMesh> read(QFile &aFile, LoadProgress *aProgress)
   {
      int tLine = 0;
      while (!aFile.atEnd())
      {
         ++tLine;
         try
         {
            record(line(aFile, &mSize.mDeclared));
         }
         catch (const std::runtime_error &aError)
         {
            require(false, QString("OBJ record %1: %2").arg(tLine).arg(QString::fromUtf8(aError.what())));
         }
         if (aProgress && tLine % 4096 == 0)
         {
            aProgress->report(int(30 * aFile.pos() / qMax<qint64>(1, aFile.size())), "Reading OBJ surfaces");
         }
      }
      // Reject a file with no printable faces before asking for its physical size.
      require(!mMeshes.isEmpty(), "No polygon faces in this OBJ. Export a triangulated mesh.");
      require(!mMasks || mMasks == mRgb.size(), "OBJ MRGB count does not match the vertices.");
      QString tNote = sizeModel(aProgress);
      palette();
      mProject.mFormat = Project::Wavefront;
      mProject.mFormatName = "Wavefront OBJ";
      if (mMissing)
      {
         tNote += " Missing or unsupported material or texture data.";
      }
      // Report material limitations without discarding usable geometry.
      if (mUnknown)
      {
         tNote += " Check suggested swatches.";
      }
      if (mSampled)
      {
         tNote += " Textures sampled per triangle.";
      }
      if (mReduced)
      {
         tNote += " Sampled palette reduced.";
      }
      mProject.mImportNote = tNote;
      return mMeshes;
   }
};
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Resolve OBJ indices and local sidecars before encoding filament paint.
 *
 * @details Use a fresh reader per file so positions and material names never leak across projects.
 *
 * @param aPath Source model path.
 * @param aProject Receives material names, author colors and import notes.
 * @param aProgress Optional progress receiver.
 *
 * @return Nonempty meshes with one triplet of tool IDs per triangle.
 * @throws std::runtime_error If geometry is invalid or exceeds import limits.
 */
//------------------------------------------------------------------------------
QVector<ObjMesh> parseObj(const QString &aPath, Project &aProject, LoadProgress *aProgress)
{
   QFile tFile(aPath);
   require(tFile.open(QIODevice::ReadOnly), "Cannot open OBJ.");
   return Reader(aProject, QDir(QFileInfo(aPath).canonicalPath())).read(tFile, aProgress);
}
} // namespace StudioImport
} // namespace ColorMapper
// UNCLASSIFIED

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Scene.cpp
 * @brief Expand a build into world-space preview faces.
 * @date 2026-12-25
 *
 * @details Assembly reads volume settings before decoding triangles, then expands objects at their
 *    build placements. PaintTree::split and the archive writer in Project.cpp must visit terminal
 *    nodes in the same order. A change to either traversal should be tested by saving a local edit and
 *    reopening it.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "MeshLimits.hpp"
#include "PartIndex.hpp"
#include "PaintCodec.hpp"
#include "Scene.hpp"
#include <QDomDocument>
#include <QMap>
#include <QMatrix4x4>
#include <QSet>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ColorMapper
{
namespace
{
using Point = QVector3D;
using Attributes = QXmlStreamAttributes;

//------------------------------------------------------------------------------
/**
 * @brief Reject a broken geometry invariant before dereferencing model data.
 *
 * @details Abort this preview pass before using invalid indices or malformed coordinates.
 *
 * @param aValid Condition required to continue.
 * @param aReason Explanation displayed when the preview cannot be built.
 *
 * @return None.
 * @throws std::runtime_error If the geometry or its metadata fails validation.
 */
//------------------------------------------------------------------------------
void check(bool aValid, const char *aReason = "Invalid model geometry")
{
   if (!aValid)
   {
      throw std::runtime_error(aReason);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Parse a bounded coordinate or transform coefficient.
 *
 * @details Reject extreme or nonfinite coordinates before they enter geometric operations.
 *
 * @param aValue Numeric XML field.
 *
 * @return Finite floating-point component.
 * @throws std::runtime_error If the geometry or its metadata fails validation.
 */
//------------------------------------------------------------------------------
template <typename Text> float number(const Text &aValue)
{
   bool tOk = false;
   float tValue = aValue.toFloat(&tOk);
   check(tOk && std::isfinite(tValue) && std::abs(tValue) < 1e9);
   return tValue;
}

//------------------------------------------------------------------------------
/**
 * @brief Read an object reference or triangle vertex index.
 *
 * @details An XML reference must be valid before it can index the local object table.
 *
 * @param aValue XML identifier or index.
 *
 * @return Nonnegative integer parsed from the field.
 * @throws std::runtime_error If the geometry or its metadata fails validation.
 */
//------------------------------------------------------------------------------
template <typename Text> int indexOf(const Text &aValue)
{
   bool tOk = false;
   int tValue = aValue.toInt(&tOk);
   check(tOk && tValue >= 0);
   return tValue;
}

//------------------------------------------------------------------------------
/**
 * @brief Placed reference to a mesh or component group.
 *
 * @details The ID identifies shared geometry. Each occurrence supplies its own transform into
 *    its parent coordinate system.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Instance
{
   int mId;
   QMatrix4x4 mTransform;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the referenced object and its optional placement transform.
    *
    * @details Transpose the serialized row-vector basis into Qt's column-vector convention.
    *
    * @param aAttr Attributes of the current XML element.
    *
    * @return No value is returned by a constructor.
    * @throws std::runtime_error If the geometry or its metadata fails validation.
    */
   //------------------------------------------------------------------------------
   explicit Instance(const Attributes &aAttr) : mId(indexOf(aAttr.value("objectid").toString()))
   {
      QString tText = aAttr.value("transform").toString().simplified();
      if (!tText.isEmpty())
      {
         QStringList tList = tText.split(' ');
         check(tList.size() == 12);
         // 3MF serializes a row-vector affine transform. Qt multiplies column vectors.
         for (int tI = 0; tI < 12; ++tI)
         {
            mTransform(tI % 3, tI / 3) = number(tList.at(tI));
         }
      }
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Local geometry and child references held before build expansion.
 *
 * @details Retain volume ranges alongside the faces they describe. Component references allow an
 *    assembly to reuse other parts without copying their geometry.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Part
{
   int mTool = 0;
   QMap<int, QPair<int, int>> mVolumes;
   QVector<Face> mFaces;
   QVector<Instance> mComponents;
};

//------------------------------------------------------------------------------
/**
 * @brief Find the extruder setting attached to an object or volume.
 *
 * @details Resolve the applicable tool from the surrounding volume and object settings.
 *
 * @param aNode Object or volume metadata element.
 *
 * @return Tool ID, or zero when the setting is inherited.
 * @throws std::runtime_error If the geometry or its metadata fails validation.
 */
//------------------------------------------------------------------------------
int toolOf(const QDomElement &aNode)
{
   int tTool = 0;
   for (QDomElement tT = aNode.firstChildElement("metadata"); !tT.isNull(); tT = tT.nextSiblingElement("metadata"))
   {
      if (tT.attribute("key") == "extruder")
      {
         tTool = indexOf(tT.attribute("value"));
      }
   }
   return tTool;
}

//------------------------------------------------------------------------------
/**
 * @brief Read the subdivision tree from right to left.
 *
 * @details Prusa writes the last child first in the bit stream. Rotating the vertices selects the
 *    split edge.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class PaintTree
{
   const QString &mText;
   int mCursor;
   int mBase;
   QVector<Face> &mFaces;
   int &mCount;
   QSet<int> &mPainted;
   PaintCodec::Format mFormat;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Bind one triangle's encoded tree to the shared leaf numbering for this mesh.
    *
    * @details The recursive traversal shares its leaf sequence with the archive writer.
    *
    * @param aText Encoded paint tree with its root at the right.
    * @param aBase Inherited tool, negative for a hidden volume.
    * @param aFaces Receives visible leaf triangles.
    * @param aCount Running XML leaf count including hidden surfaces.
    * @param aPainted Receives explicit tool IDs, including paint on hidden volumes.
    * @param aFormat Encoding used for leaf tool IDs.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   PaintTree(const QString &aText, int aBase, QVector<Face> &aFaces, int &aCount, QSet<int> &aPainted,
             PaintCodec::Format aFormat)
       : mText(aText), mCursor(aText.size()), mBase(aBase), mFaces(aFaces), mCount(aCount), mPainted(aPainted),
         mFormat(aFormat)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Expand a subdivision in the same child order used when rewriting the paint string.
    *
    * @details Each terminal region becomes a pickable face. Keep its stable leaf identifier separate
    *    from its screen index.
    *
    * @param aA First corner in object space.
    * @param aB Second corner in object space.
    * @param aC Third corner in object space.
    * @param aDepth Current recursion depth, starting at zero.
    *
    * @return None.
    * @throws std::runtime_error If the geometry or its metadata fails validation.
    */
   //------------------------------------------------------------------------------
   void split(Point aA, Point aB, Point aC, int aDepth = 0)
   {
      check(aDepth < 64, "Paint subdivision is too deep");
      int tCode = mText.isEmpty() ? 0 : PaintCodec::digit(mText, mCursor);
      int tSides = tCode & 3;
      int tState = tCode >> 2;
      if (!tSides)
      {
         tState = PaintCodec::leaf(tCode, mText, mCursor, mFormat);
         // Count explicit paint even on hidden volumes and unbuilt objects.
         if (tState)
         {
            mPainted.insert(tState);
         }
         // A hidden leaf still occupies a position in the serialized tree.
         // Increment before testing visibility to keep later part edits aligned.
         check(++mCount <= MeshLimits::PreviewFaces, "Preview exceeds twelve million faces after paint expansion");
         if (mBase >= 0)
         {
            mFaces.append(Face{aA, aB, aC, tState ? tState : mBase, mCount, 0});
         }
      }
      else
      {
         check(tState < 3);
         const Point tPoints[] = {aA, aB, aC};
         Point tX = tPoints[tState], tY = tPoints[(tState + 1) % 3], tZ = tPoints[(tState + 2) % 3];
         Point tXy = (tX + tY) * .5f, tYz = (tY + tZ) * .5f, tZx = (tZ + tX) * .5f;
         int tD = aDepth + 1;
         if (tSides == 1)
         {
            split(tYz, tZ, tX, tD);
            split(tX, tY, tYz, tD);
         }
         else if (tSides == 2)
         {
            split(tY, tZ, tZx, tD);
            split(tXy, tY, tZx, tD);
            split(tX, tXy, tZx, tD);
         }
         else
         {
            split(tXy, tYz, tZx, tD);
            split(tYz, tZ, tZx, tD);
            split(tXy, tY, tYz, tD);
            split(tX, tXy, tZx, tD);
         }
      }
      if (!aDepth)
      {
         check(!mCursor);
      }
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Local object definitions and build references used to create a scene.
 *
 * @details The build list can refer to the same definition several times. Expansion preserves
 *    placement order and the original paint references.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Assembly
{
   QMap<int, Part> mParts;
   QVector<Instance> mBuild;
   QSet<int> mStack;
   int mVisits = 0;
   LoadProgress *mProgress = nullptr;
   int mFaceCount = 0;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Index object defaults and volume ranges before visiting the mesh.
    *
    * @details Read volume boundaries before assigning inherited colors to individual triangles.
    *
    * @param aConfig Prusa object and volume configuration XML.
    *
    * @return None.
    * @throws std::runtime_error If the geometry or its metadata fails validation.
    */
   //------------------------------------------------------------------------------
   void settings(const QByteArray &aConfig)
   {
      if (!aConfig.isEmpty())
      {
         QDomDocument tDoc;
         check(bool(tDoc.setContent(aConfig)));
         QDomNodeList tObjects = tDoc.elementsByTagName("object");
         for (int tI = 0; tI < tObjects.size(); ++tI)
         {
            QDomElement tObj = tObjects.at(tI).toElement();
            Part &tPart = mParts[indexOf(tObj.attribute("id"))];
            tPart.mTool = toolOf(tObj);
            for (QDomElement tV = tObj.firstChildElement("volume"); !tV.isNull(); tV = tV.nextSiblingElement("volume"))
            {
               int tFirst = indexOf(tV.attribute("firstid")), tLast = indexOf(tV.attribute("lastid"));
               check(tFirst <= tLast);
               int tTool = toolOf(tV);
               for (QDomElement tM = tV.firstChildElement("metadata"); !tM.isNull();
                    tM = tM.nextSiblingElement("metadata"))
               {
                  if ((tM.attribute("key") == "volume_type" && tM.attribute("value") != "ModelPart" &&
                       tM.attribute("value") != "0") ||
                      (tM.attribute("key") == "modifier" && tM.attribute("value") == "1"))
                  {
                     tTool = -1;
                  }
               }
               tPart.mVolumes[tFirst] = qMakePair(tLast, tTool);
            }
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the volume override or use the object tool.
    *
    * @details A more specific volume setting takes priority over the containing object.
    *
    * @param aPart Mesh owning this triangle.
    * @param aIndex Zero-based triangle index within the object.
    * @param aRangeId Receives the start of the matching volume range, or -1.
    *
    * @return Effective volume or object tool.
    */
   //------------------------------------------------------------------------------
   static int triangleTool(const Part &aPart, int aIndex, int &aRangeId)
   {
      int tTool = aPart.mTool;

      QMap<int, QPair<int, int>>::const_iterator tRange = aPart.mVolumes.upperBound(aIndex);
      if (tRange != aPart.mVolumes.constBegin())
      {
         --tRange;
         if (aIndex <= tRange.value().first)
         {
            aRangeId = tRange.key();
            if (tRange.value().second)
            {
               tTool = tRange.value().second;
            }
         }
      }
      return tTool;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Decode object-local geometry and build references before expanding instances.
    *
    * @details Collect local meshes and references first. A later expansion supplies each instance's
    *    world transform.
    *
    * @param aModel Model XML with optional triangle paint.
    * @param aPainted Receives explicit tool IDs, including paint on hidden volumes.
    * @param aProgress Optional progress receiver.
    *
    * @return None.
    * @throws std::runtime_error If the geometry or its metadata fails validation.
    */
   //------------------------------------------------------------------------------
   void parse(const QByteArray &aModel, QSet<int> &aPainted, LoadProgress *aProgress)
   {
      mProgress = aProgress;
      // Read the member incrementally so geometry can be processed in document order.
      QXmlStreamReader tXml(aModel);
      int tEvents = 0;
      QVector<Point> tPoints;
      QSet<int> tSeen;
      int tIndex = 0, tCount = 0, tVolume = 0, tLastRange = -2;
      PaintCodec::Format tFormat = PaintCodec::Legacy;
      Part *tPart = nullptr;
      while (!tXml.atEnd())
      {
         tXml.readNext();
         check(!tXml.isDTD(), "DTD declarations are unsupported.");
         if (mProgress && (++tEvents % 4096) == 0)
         {
            mProgress->report(25 + int(qBound(0LL, 63 * tXml.characterOffset() / qMax<qint64>(1, aModel.size()), 63LL)),
                              QStringLiteral("Reading vertices and painted triangles"));
         }
         if (tXml.isEndElement() && tXml.name() == QLatin1String("object"))
         {
            tPart = nullptr;
         }
         if (!tXml.isStartElement())
         {
            continue;
         }
         const Attributes tAttr = tXml.attributes();
         check(!tAttr.hasAttribute(QLatin1String("paint_color")), "Unsupported paint format");
         if (tXml.name() == QLatin1String("metadata") &&
             tAttr.value("name") == QLatin1String("slic3rpe:MmPaintingVersion"))
         {
            tFormat = PaintCodec::version(tXml.readElementText());
         }
         else if (tXml.name() == QLatin1String("object"))
         {
            int tId = indexOf(tAttr.value("id"));
            check(!tSeen.contains(tId));
            tSeen.insert(tId);
            tPart = &mParts[tId];
            tPoints.clear();
            tIndex = 0;
            tLastRange = -2;
         }
         else if (tXml.name() == QLatin1String("item"))
         {
            mBuild.append(Instance(tAttr));
         }
         else if (tXml.name() == QLatin1String("component") && tPart)
         {
            tPart->mComponents.append(Instance(tAttr));
         }
         else if (tXml.name() == QLatin1String("vertex") && tPart)
         {
            check(tPoints.size() < MeshLimits::Vertices);
            tPoints.append(Point(number(tAttr.value("x")), number(tAttr.value("y")), number(tAttr.value("z"))));
         }
         else if (tXml.name() == QLatin1String("triangle") && tPart)
         {
            int tRangeId = -1;
            const int tTool = triangleTool(*tPart, tIndex, tRangeId);
            ++tIndex;
            // Keep XML leaf numbers in sync even for hidden modifier volumes.
            if (tRangeId != tLastRange)
            {
               tVolume = tCount + 1;
            }
            tLastRange = tRangeId;
            int tStart = tPart->mFaces.size();
            int tA = indexOf(tAttr.value("v1")), tB = indexOf(tAttr.value("v2")), tC = indexOf(tAttr.value("v3"));
            check(qMax(tA, qMax(tB, tC)) < tPoints.size());
            QString tPaint = tAttr.value("slic3rpe:mmu_segmentation").toString();
            PaintTree(tPaint, tTool, tPart->mFaces, tCount, aPainted, tFormat)
                .split(tPoints.at(tA), tPoints.at(tB), tPoints.at(tC));
            for (int tI = tStart; tI < tPart->mFaces.size(); ++tI)
            {
               tPart->mFaces[tI].mVolume = tVolume;
            }
         }
      }
      mFaceCount = tCount;
      check(!tXml.hasError() && !mBuild.isEmpty(), "Missing or invalid 3MF build");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Place a component subtree while preserving the original XML leaf IDs.
    *
    * @details Compose parent and local transforms once per instance before visiting its children.
    *
    * @param aItem Current build instance.
    * @param aParent Parent transform into world space.
    * @param aTool Tool inherited from the parent instance.
    * @param aFaces Receives transformed world-space faces.
    *
    * @return None.
    * @throws std::runtime_error If the geometry or its metadata fails validation.
    */
   //------------------------------------------------------------------------------
   void append(const Instance &aItem, const QMatrix4x4 &aParent, int aTool, QVector<Face> &aFaces)
   {
      check(++mVisits < 100000 && mStack.size() < 64 && !mStack.contains(aItem.mId) && mParts.contains(aItem.mId),
            "Invalid component tree");
      mStack.insert(aItem.mId);
      const Part &tPart = mParts.find(aItem.mId).value();
      QMatrix4x4 tMatrix = aParent * aItem.mTransform;
      int tTool = tPart.mTool ? tPart.mTool : aTool;
      check(tPart.mFaces.size() + aFaces.size() <= MeshLimits::PreviewFaces,
            "Preview exceeds twelve million faces after paint expansion");
      for (const Face &tF : tPart.mFaces)
      {
         Face tFace = {tMatrix.map(tF.mA),          tMatrix.map(tF.mB), tMatrix.map(tF.mC),
                       tF.mTool ? tF.mTool : tTool, tF.mLeaf,           tF.mVolume};
         for (const Point &tP : {tFace.mA, tFace.mB, tFace.mC})
         {
            check(tP.lengthSquared() < 1e20f);
         }
         aFaces.append(tFace);
         if (mProgress && aFaces.size() % 8192 == 0)
         {
            mProgress->report(88 + int(qMin<qint64>(9, 9LL * aFaces.size() / qMax(1, mFaceCount))),
                              QStringLiteral("Positioning model parts"));
         }
      }
      for (const Instance &tChild : tPart.mComponents)
      {
         append(tChild, tMatrix, tTool, aFaces);
      }
      // Only the active ancestry is a cycle risk. A sibling can legally reuse
      // this object with a different placement and the same underlying leaves.
      mStack.remove(aItem.mId);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Expand the build list in order and reject an empty printable scene.
    *
    * @details Reserve for expanded faces and traverse build items in their original order.
    *
    * @param aFaces Receives all visible world-space faces.
    *
    * @return None.
    * @throws std::runtime_error If the geometry or its metadata fails validation.
    */
   //------------------------------------------------------------------------------
   void build(QVector<Face> &aFaces)
   {
      aFaces.reserve(mFaceCount);
      for (const Instance &tI : mBuild)
      {
         append(tI, QMatrix4x4(), 0, aFaces);
      }
      check(!aFaces.isEmpty(), "No printable mesh found");
   }
};
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Build world-space geometry.
 *
 * @details A preview failure is recorded in mWarning so callers can distinguish it from a missing tool
 *    assignment. Discard partially decoded faces if the mesh cannot be represented and retain a
 *    diagnostic.
 *
 * @param aModel Model XML data.
 * @param aConfig Object and volume metadata.
 * @param aProgress Optional progress receiver.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Scene::read(const QByteArray &aModel, const QByteArray &aConfig, LoadProgress *aProgress)
{
   mFaces.clear();
   mPaintedTools.clear();
   mWarning.clear();
   try
   {
      Assembly tAssembly;
      tAssembly.settings(aConfig);
      tAssembly.parse(aModel, mPaintedTools, aProgress);
      tAssembly.build(mFaces);
   }
   catch (const std::runtime_error &tE)
   {
      mFaces.clear();
      mPaintedTools.clear();
      mWarning = QString::fromUtf8(tE.what());
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Join same-source faces along shared edges within one volume.
 *
 * @details A reused mesh has only one paint stream, so never silently edit every instance. Selection
 *    is constrained by connectivity and source identity rather than color alone.
 *
 * @param aFace Triangle index.
 *
 * @return Mask of faces belonging to the clicked component.
 */
//------------------------------------------------------------------------------
QBitArray Scene::connectedPart(int aFace) const
{
   PartIndex tIndex;
   return tIndex.select(*this, aFace);
}

} // namespace ColorMapper

// UNCLASSIFIED

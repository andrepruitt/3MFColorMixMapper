#include "PaintCodec.h"
#include "Scene.h"
#include <QDomDocument>
#include <QMap>
#include <QMatrix4x4>
#include <QSet>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace
{
using Point = QVector3D;
using Attributes = QXmlStreamAttributes;
const int Limit = 3000000;
void check(bool aValid, const char *aReason = "Invalid model geometry")
{
  if (!aValid)
    throw std::runtime_error(aReason);
}
template <typename Text>
float number(const Text &aValue)
{
  bool tOk = false;
  float tValue = aValue.toFloat(&tOk);
  check(tOk && std::isfinite(tValue) && std::abs(tValue) < 1e9);
  return tValue;
}
template <typename Text>
int indexOf(const Text &aValue)
{
  bool tOk = false;
  int tValue = aValue.toInt(&tOk);
  check(tOk && tValue >= 0);
  return tValue;
}
struct Instance
{
  int id;
  QMatrix4x4 transform;
  explicit Instance(const Attributes &aAttr) : id(indexOf(aAttr.value("objectid").toString()))
  {
    QString tText = aAttr.value("transform").toString().simplified();
    if (!tText.isEmpty())
    {
      QStringList tList = tText.split(' ');
      check(tList.size() == 12);
      // 3MF serializes a row-vector affine transform. Qt multiplies column vectors.
      for (int i = 0; i < 12; ++i)
        transform(i % 3, i / 3) = number(tList.at(i));
    }
  }
};
struct Part
{
  int tool = 0;
  QMap<int, QPair<int, int>> volumes;
  QVector<Face> faces;
  QVector<Instance> components;
};
int toolOf(const QDomElement &aNode)
{
  int tTool = 0;
  for (QDomElement t = aNode.firstChildElement("metadata"); !t.isNull();
       t = t.nextSiblingElement("metadata"))
  {
    if (t.attribute("key") == "extruder")
      tTool = indexOf(t.attribute("value"));
  }
  return tTool;
}

/** Read the subdivision tree from right to left. Prusa writes the last
 * child first in the bit stream. Rotating the vertices selects the split edge. */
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
  PaintTree(const QString &aText, int aBase, QVector<Face> &aFaces, int &aCount,
            QSet<int> &aPainted, PaintCodec::Format aFormat)
      : mText(aText), mCursor(aText.size()), mBase(aBase), mFaces(aFaces), mCount(aCount),
        mPainted(aPainted), mFormat(aFormat)
  {
  }
  void split(Point aA, Point aB, Point aC, int aDepth = 0)
  {
    check(aDepth < 64, "Paint subdivision is too deep");
    int tCode = mText.isEmpty() ? 0 : PaintCodec::digit(mText,mCursor);
    int tSides = tCode & 3;
    int tState = tCode >> 2;
    if (!tSides)
    {
      tState = PaintCodec::leaf(tCode,mText,mCursor,mFormat);
      // Count explicit paint even on hidden volumes and unbuilt objects.
      if (tState)
        mPainted.insert(tState);
      check(++mCount <= Limit, "Preview exceeds three million triangles");
      if (mBase >= 0)
        mFaces.append(Face{aA, aB, aC, tState ? tState : mBase, mCount, 0});
    }
    else
    {
      check(tState < 3);
      const Point tPoints[] = {aA, aB, aC};
      Point x = tPoints[tState], y = tPoints[(tState + 1) % 3], z = tPoints[(tState + 2) % 3];
      Point xy = (x + y) * .5f, yz = (y + z) * .5f, zx = (z + x) * .5f;
      int d = aDepth + 1;
      if (tSides == 1)
      {
        split(yz, z, x, d);
        split(x, y, yz, d);
      }
      else if (tSides == 2)
      {
        split(y, z, zx, d);
        split(xy, y, zx, d);
        split(x, xy, zx, d);
      }
      else
      {
        split(xy, yz, zx, d);
        split(yz, z, zx, d);
        split(xy, y, yz, d);
        split(x, xy, zx, d);
      }
    }
    if (!aDepth)
      check(!mCursor);
  }
};
class Assembly
{
  QMap<int, Part> mParts;
  QVector<Instance> mBuild;
  QSet<int> mStack;
  int mVisits = 0;
  LoadProgress *mProgress = nullptr;
  int mFaceCount = 0;

public:
  void settings(const QByteArray &aConfig)
  {
    if (!aConfig.isEmpty())
    {
      QDomDocument tDoc;
      check(bool(tDoc.setContent(aConfig)));
      QDomNodeList tObjects = tDoc.elementsByTagName("object");
      for (int i = 0; i < tObjects.size(); ++i)
      {
        QDomElement tObj = tObjects.at(i).toElement();
        Part &tPart = mParts[indexOf(tObj.attribute("id"))];
        tPart.tool = toolOf(tObj);
        for (QDomElement v = tObj.firstChildElement("volume"); !v.isNull();
             v = v.nextSiblingElement("volume"))
        {
          int tFirst = indexOf(v.attribute("firstid")), tLast = indexOf(v.attribute("lastid"));
          check(tFirst <= tLast);
          int tTool = toolOf(v);
          for (QDomElement m = v.firstChildElement("metadata"); !m.isNull();
               m = m.nextSiblingElement("metadata"))
          {
            if ((m.attribute("key") == "volume_type" && m.attribute("value") != "ModelPart" &&
                 m.attribute("value") != "0") ||
                (m.attribute("key") == "modifier" && m.attribute("value") == "1"))
              tTool = -1;
          }
          tPart.volumes[tFirst] = qMakePair(tLast, tTool);
        }
      }
    }
  }
  void parse(const QByteArray &aModel, QSet<int> &aPainted, LoadProgress *aProgress)
  {
    mProgress = aProgress;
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
        mProgress->report(
            25 + int(qBound(
                     0LL, 63 * tXml.characterOffset() / qMax<qint64>(1, aModel.size()), 63LL)),
            QStringLiteral("Reading vertices and painted triangles"));
      if (tXml.isEndElement() && tXml.name() == QLatin1String("object"))
        tPart = nullptr;
      if (!tXml.isStartElement())
        continue;
      const Attributes tAttr = tXml.attributes();
      check(!tAttr.hasAttribute(QLatin1String("paint_color")), "Unsupported paint format");
      if (tXml.name() == QLatin1String("metadata") &&
          tAttr.value("name") == QLatin1String("slic3rpe:MmPaintingVersion"))
        tFormat = PaintCodec::version(tXml.readElementText());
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
        mBuild.append(Instance(tAttr));
      else if (tXml.name() == QLatin1String("component") && tPart)
        tPart->components.append(Instance(tAttr));
      else if (tXml.name() == QLatin1String("vertex") && tPart)
      {
        check(tPoints.size() < 3 * Limit);
        tPoints.append(Point(number(tAttr.value("x")),
                             number(tAttr.value("y")),
                             number(tAttr.value("z"))));
      }
      else if (tXml.name() == QLatin1String("triangle") && tPart)
      {
        int tTool = tPart->tool;
        int tRangeId = -1;
        QMap<int, QPair<int, int>>::const_iterator tRange = tPart->volumes.upperBound(tIndex);
        if (tRange != tPart->volumes.constBegin())
        {
          --tRange;
          if (tIndex <= tRange.value().first)
          {
            tRangeId = tRange.key();
            if (tRange.value().second)
              tTool = tRange.value().second;
          }
        }
        ++tIndex;
        // Keep XML leaf numbers in sync even for hidden modifier volumes.
        if (tRangeId != tLastRange)
          tVolume = tCount + 1;
        tLastRange = tRangeId;
        int tStart = tPart->faces.size();
        int a = indexOf(tAttr.value("v1")), b = indexOf(tAttr.value("v2")),
            c = indexOf(tAttr.value("v3"));
        check(qMax(a, qMax(b, c)) < tPoints.size());
        QString tPaint = tAttr.value("slic3rpe:mmu_segmentation").toString();
        PaintTree(tPaint, tTool, tPart->faces, tCount, aPainted,tFormat)
            .split(tPoints.at(a), tPoints.at(b), tPoints.at(c));
        for (int i = tStart; i < tPart->faces.size(); ++i)
          tPart->faces[i].volume = tVolume;
      }
    }
    mFaceCount = tCount;
    check(!tXml.hasError() && !mBuild.isEmpty(), "Missing or invalid 3MF build");
  }
  void append(const Instance &aItem, const QMatrix4x4 &aParent, int aTool, QVector<Face> &aFaces)
  {
    check(++mVisits < 100000 && mStack.size() < 64 && !mStack.contains(aItem.id) &&
              mParts.contains(aItem.id),
          "Invalid component tree");
    mStack.insert(aItem.id);
    const Part &tPart = mParts.find(aItem.id).value();
    QMatrix4x4 tMatrix = aParent * aItem.transform;
    int tTool = tPart.tool ? tPart.tool : aTool;
    check(tPart.faces.size() + aFaces.size() <= Limit, "Preview exceeds three million triangles");
    for (const Face &f : tPart.faces)
    {
      Face tFace = {tMatrix.map(f.a), tMatrix.map(f.b), tMatrix.map(f.c),
                    f.tool ? f.tool : tTool, f.leaf, f.volume};
      for (const Point &p : {tFace.a, tFace.b, tFace.c})
        check(p.lengthSquared() < 1e20f);
      aFaces.append(tFace);
      if (mProgress && aFaces.size() % 8192 == 0)
        mProgress->report(88 + int(qMin<qint64>(9, 9LL * aFaces.size() / qMax(1, mFaceCount))),
                          QStringLiteral("Positioning model parts"));
    }
    for (const Instance &tChild : tPart.components)
      append(tChild, tMatrix, tTool, aFaces);
    mStack.remove(aItem.id);
  }
  void build(QVector<Face> &aFaces)
  {
    aFaces.reserve(mFaceCount);
    for (const Instance &i : mBuild)
      append(i, QMatrix4x4(), 0, aFaces);
    check(!aFaces.isEmpty(), "No printable mesh found");
  }
};
} // namespace
void Scene::read(const QByteArray &aModel, const QByteArray &aConfig, LoadProgress *aProgress)
{
  faces.clear();
  paintedTools.clear();
  warning.clear();
  try
  {
    Assembly tAssembly;
    tAssembly.settings(aConfig);
    tAssembly.parse(aModel, paintedTools, aProgress);
    tAssembly.build(faces);
  }
  catch (const std::runtime_error &e)
  {
    faces.clear();
    paintedTools.clear();
    warning = QString::fromUtf8(e.what());
  }
}

namespace
{
/** Compare endpoints exactly. Nearby shells and point contacts must stay separate. */
struct Edge
{
  QVector3D a, b;
  Edge(QVector3D aStart, QVector3D aEnd) : a(aStart), b(aEnd)
  {
    for (int k = 0; k < 3; ++k)
      if (a[k] != b[k])
      {
        if (a[k] > b[k])
          std::swap(a, b);
        break;
      }
  }
  bool operator==(const Edge &e) const { return a == e.a && b == e.b; }
};
struct EdgeHash
{
  size_t operator()(const Edge &e) const
  {
    size_t h = 0;
    for (int i = 0; i < 3; ++i)
    {
      h = h * 16777619u ^ std::hash<float>()(e.a[i]);
      h = h * 16777619u ^ std::hash<float>()(e.b[i]);
    }
    return h;
  }
};
int root(QVector<int> &aParent, int i)
{
  while (aParent[i] != i)
  {
    aParent[i] = aParent[aParent[i]];
    i = aParent[i];
  }
  return i;
}
} // namespace
/** Join same-source faces along shared edges within one volume. A reused
 * mesh has only one paint stream, so never silently edit every instance. */
QBitArray Scene::connectedPart(int aFace) const
{
  PartIndex tIndex;
  return tIndex.select(*this, aFace);
}

QBitArray PartIndex::select(const Scene &aScene, int aFace)
{
  const QVector<Face> &faces = aScene.faces;
  QBitArray tRegion;
  if (aFace >= 0 && aFace < faces.size())
  {
    const Face &tSeed = faces.at(aFace);
    int tCopies = 0;
    for (const Face &f : faces)
      if (f.leaf == tSeed.leaf)
        ++tCopies;
    if (tCopies == 1)
    {
      // A different scene or a seed outside the indexed tool/volume
      // invalidates the labels. Recheck shared paint leaves on every pick.
      if (mFaces.constData() != faces.constData() || mLabels.size() != faces.size() ||
          mLabels.at(aFace) < 0)
      {
        mFaces = faces;
        mLabels.fill(-1, faces.size());
        std::unordered_map<Edge, int, EdgeHash> tEdges;
        for (int i = 0; i < faces.size(); ++i)
        {
          const Face &f = faces.at(i);
          if (f.tool != tSeed.tool || f.volume != tSeed.volume)
            continue;
          mLabels[i] = i;
          for (const Edge &e : {Edge(f.a, f.b), Edge(f.b, f.c), Edge(f.c, f.a)})
          {
            if (e.a == e.b)
              continue;
            const std::pair<std::unordered_map<Edge, int, EdgeHash>::iterator, bool> tHit =
                tEdges.emplace(e, i);
            if (!tHit.second)
            {
              int tOther = root(mLabels, tHit.first->second);
              int tHere = root(mLabels, i);
              mLabels[tHere] = tOther;
            }
          }
        }
        for (int i = 0; i < faces.size(); ++i)
          if (mLabels.at(i) >= 0)
            mLabels[i] = root(mLabels, i);
      }
      const int tRoot = mLabels.at(aFace);
      tRegion.resize(faces.size());
      for (int i = 0; i < faces.size(); ++i)
        if (mLabels.at(i) == tRoot)
          tRegion.setBit(i);
    }
  }
  return tRegion;
}

#include "ColorMix.h"
#include "Comparison.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <QThread>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <functional>
#include <future>
#include <limits>

Comparison::Comparison(QWidget *aParent) : QWidget(aParent)
{
  mSettle.setSingleShot(true);
  connect(&mSettle, &QTimer::timeout, this, &Comparison::settle);
  setMinimumHeight(175);
  setCursor(Qt::OpenHandCursor);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}
void Comparison::setScene(const Scene &aScene, const PartEdits &aEdits)
{
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
  mGpu.clearMesh();
#endif
  mUsingGpu = false;
  mPartIndex = PartIndex();
  mScene = aScene;
  mFirstPaintPending = true;
  mMap.clear();
  mEdits = aEdits;
  mHistory.clear();
  refreshTargets();
  selectTool(0, false);
  mVisibleTools.clear();
  if (!mScene.faces.isEmpty())
  {
    QVector3D lo = mScene.faces.constFirst().a, hi = lo;
    for (const Face &f : static_cast<const Scene &>(mScene).faces)
    {
      mVisibleTools.insert(f.tool);
      for (const QVector3D &v : {f.a, f.b, f.c})
      {
        for (int k = 0; k < 3; ++k)
        {
          lo[k] = qMin(lo[k], v[k]);
          hi[k] = qMax(hi[k], v[k]);
        }
      }
    }
    mCenter = (hi + lo) * .5f;
    mExtent = (hi - lo) * .5f;
    mRadius = qMax(.000001f, (hi - lo).length() * .5f);
  }
  resetView();
}
void Comparison::setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap)
{
  mSource = aSource;
  mRack = aRack;
  mMap = aMap;
  mColorsDirty = true;
  update();
}

/** Keep palette changes and any displaced assignments together in history.
 * Qt containers share the old data until an actual change is needed. */
class Comparison::ConfigurationCommand : public QUndoCommand
{
  struct State
  {
    Palette source, rack;
    Mapping map;
    PartEdits edits;
    PrinterProfiles profiles;
    QJsonArray mixes;
    ColorMix::Mode mode;
  };
  Comparison &mView;
  State mBefore, mAfter;

  void apply(const State &aState)
  {
    mView.selectTool(0, false);
    mView.mSource = aState.source;
    mView.mRack = aState.rack;
    mView.mMixes = aState.mixes;
    mView.mMatchMode = aState.mode;
    mView.mProfiles = aState.profiles;
    mView.mMap = aState.map;
    mView.mEdits = aState.edits;
    mView.refreshTargets();
    emit mView.configurationChanged();
    emit mView.mappingChanged();
  }

public:
  ConfigurationCommand(Comparison &aView, const Palette &aSource, const Palette &aRack,
                       const PrinterProfiles &aProfiles, const QJsonArray &aMixes)
      : QUndoCommand("colors and printer tools"), mView(aView),
        mBefore{aView.mSource, aView.mRack, aView.mMap, aView.mEdits, aView.mProfiles, aView.mMixes, aView.mMatchMode},
        mAfter{aSource, aRack, aView.mMap, aView.mEdits, aProfiles, aMixes, aView.mMatchMode}
  {
    if (aRack.size() != mBefore.rack.size() || aMixes.size() != mBefore.mixes.size())
    {
      for (int &tTarget : mAfter.map)
        tTarget = translate(tTarget);
      PartEdits::iterator tIt = mAfter.edits.begin();
      while (tIt != mAfter.edits.end())
      {
        tIt.value() = translate(tIt.value());
        if (!tIt.value())
          tIt = mAfter.edits.erase(tIt);
        else
          ++tIt;
      }
    }
  }

  void setMode(ColorMix::Mode aMode) { mAfter.mode = aMode; }

  void setPlan(const ColorMix::Plan &aPlan)
  {
    mAfter.map = aPlan.map;
    mAfter.edits = aPlan.edits;
  }

  /** Keep V1 on V1 when the number of physical slots changes. */
  int translate(int aTool) const
  {
    const int tVirtual = aTool - mBefore.rack.size();
    if (tVirtual > 0)
      return tVirtual <= mAfter.mixes.size() ? mAfter.rack.size()+tVirtual : 0;
    return aTool <= mAfter.rack.size() ? aTool : 0;
  }
  void undo() override { apply(mBefore); }
  void redo() override { apply(mAfter); }
};

/** Use the same initial assignments when opening a plate and resetting it. */
Mapping Comparison::initialMapping(const Project &aProject, const Palette &aSources,
                                   const Palette &aRack, const QJsonArray &aMixes)
{
  const Palette tChoices = ColorMix::destinations(aRack,aMixes);
  Mapping tMap;
  if (aProject.needsConversion())
  {
    Palette tKnown;
    for (int tId : aSources.keys())
      if (aSources.value(tId).isValid())
        tKnown[tId] = aSources.value(tId);
    if (!tKnown.isEmpty())
      tMap = Project::match(tKnown,tChoices);
    for (int tId : aSources.keys())
      if (!tMap.contains(tId))
        tMap.insert(tId,0);
    return tMap;
  }
  for (int tId : aSources.keys())
  {
    const int tMix = ColorMix::indexOf(aProject.mixes,tId);
    if (tMix >= 0)
      tMap[tId] = tMix < aMixes.size() ? aRack.size()+tMix+1 : 0;
    else
      tMap[tId] = tId <= aRack.size() ? tId : Project::nearestTool(aSources.value(tId),tChoices);
  }
  return tMap;
}

Palette Comparison::openingColors(const Project &aProject) const
{
  const Palette tPreview = aProject.previewColors();
  Palette tSources;
  for (int tId : mSource.keys())
    tSources[tId] = tPreview.value(tId);
  return tSources;
}

/** Restore the active plate using the current spool colors and tool count. */
bool Comparison::resetMapping(const Project &aProject)
{
  const Palette tSources = openingColors(aProject);
  ColorMix::Plan tPlan;
  tPlan.mixes = ColorMix::fit(aProject,aProject.colors,mRack,aProject.mixes);
  if (!ColorMix::valid(tPlan.mixes,mRack.size()))
    tPlan.mixes = QJsonArray();
  tPlan.map = initialMapping(aProject,tSources,mRack,tPlan.mixes);
  if (tSources == mSource && tPlan.map == mMap && tPlan.mixes == mMixes && mEdits.isEmpty())
    return false;
  ConfigurationCommand *tCommand = new ConfigurationCommand(*this,tSources,mRack,mProfiles,tPlan.mixes);
  tCommand->setPlan(tPlan);
  tCommand->setText("Reset mapping");
  mHistory.push(tCommand);
  return true;
}

/** Build the final result before changing the view. ColorMix::match reads
 * imported recipes from the project. Empty overrides discard prior edits. */
void Comparison::resetAndMatch(const Project &aProject, ColorMix::Mode aMode)
{
  const Palette tSources = openingColors(aProject);
  const ColorMix::Plan tPlan = ColorMix::match(aProject,tSources,mRack,{}, {},aMode);
  ConfigurationCommand *tCommand = new ConfigurationCommand(*this,tSources,mRack,mProfiles,tPlan.mixes);
  tCommand->setMode(aMode);
  tCommand->setPlan(tPlan);
  tCommand->setText("Change mode and auto-match");
  mHistory.push(tCommand);
}

/** The button reuses the current edits instead of resetting the plate. */
void Comparison::autoMatch(const Project &aProject, const Palette &aSource, ColorMix::Mode aMode)
{
  const ColorMix::Plan tPlan = ColorMix::match(aProject,aSource,mRack,mMixes,mEdits,aMode);
  if (tPlan.mixes == mMixes && tPlan.edits == mEdits && tPlan.map == mMap)
    return;
  ConfigurationCommand *tCommand = new ConfigurationCommand(*this,mSource,mRack,mProfiles,tPlan.mixes);
  tCommand->setMode(aMode);
  tCommand->setPlan(tPlan);
  tCommand->setText("Auto-match colors and ColorMix recipes");
  mHistory.push(tCommand);
}

void Comparison::changeMixes(const QJsonArray &aMixes)
{
  if (aMixes != mMixes && ColorMix::valid(aMixes,mRack.size()))
  {
    ConfigurationCommand *tCommand = new ConfigurationCommand(*this,mSource,mRack,mProfiles,aMixes);
    tCommand->setText("ColorMix recipes");
    mHistory.push(tCommand);
  }
}

void Comparison::configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles)
{
  const Palette tRack = aProfiles.printers.at(aProfiles.active).rack();
  if (!(aProfiles == mProfiles) || aSource != mSource || tRack != mRack)
    mHistory.push(new ConfigurationCommand(*this, aSource, tRack, aProfiles,
        ColorMix::valid(mMixes,tRack.size()) ? mMixes : QJsonArray()));
}

void Comparison::configure(const Palette &aSource, const Palette &aRack)
{
  if (!aRack.isEmpty() && aRack.size() <= Project::MaxTools &&
      (aSource != mSource || aRack != mRack))
    mHistory.push(new ConfigurationCommand(*this, aSource, aRack, mProfiles,
        ColorMix::valid(mMixes,aRack.size()) ? mMixes : QJsonArray()));
}

/** Capture the previous color, including the invalid "Set color" state.
 * A command changes only one swatch. Auto-match remains a separate action. */
class Comparison::ColorCommand : public QUndoCommand
{
  Comparison &mView;
  const int mTool;
  const bool mPrinter;
  const QColor mBefore, mAfter;

  void apply(const QColor &aColor)
  {
    Palette &tPalette = mPrinter ? mView.mRack : mView.mSource;
    tPalette[mTool] = aColor;
    if (mPrinter && !mView.mProfiles.printers.isEmpty())
      mView.mProfiles.printers[mView.mProfiles.active].colors[mTool] = aColor;
    mView.mColorsDirty = true;
    mView.update();
    emit mView.swatchChanged(mTool, mPrinter, aColor);
  }

public:
  ColorCommand(Comparison &aView, int aTool, bool aPrinter, const QColor &aOld,
               const QColor &aNew)
      : QUndoCommand(
            QString(aPrinter ? "printer tool %1 color change" : "source tool %1 color change")
                .arg(aTool)),
        mView(aView), mTool(aTool), mPrinter(aPrinter), mBefore(aOld), mAfter(aNew)
  {
  }
  void undo() override { apply(mBefore); }
  void redo() override { apply(mAfter); }
};

void Comparison::changeColor(int aTool, bool aPrinter, const QColor &aColor)
{
  const Palette &tPalette = aPrinter ? mRack : mSource;
  const QColor tOld = tPalette.value(aTool);
  // Canceling or confirming an unchanged RGB value must preserve redo.
  if (aColor.isValid() && tPalette.contains(aTool) &&
      (!tOld.isValid() || tOld.rgb() != aColor.rgb()))
    mHistory.push(new ColorCommand(*this, aTool, aPrinter, tOld, QColor::fromRgb(aColor.rgb())));
}

/** Restore only known file colors on this plate. Start the macro lazily
 * so pressing the button on an unchanged palette preserves redo history. */
int Comparison::restoreAuthorColors(const Palette &aFileColors)
{
  int tChanged = 0;
  const QList<int> tIds = mSource.keys();
  for (int tId : tIds)
  {
    const QColor tFile = aFileColors.value(tId);
    const QColor tCurrent = mSource.value(tId);
    if (tFile.isValid() && (!tCurrent.isValid() || tCurrent.rgb() != tFile.rgb()))
    {
      if (!tChanged)
        mHistory.beginMacro("Restore author colors");
      changeColor(tId,false,tFile);
      ++tChanged;
    }
  }
  if (tChanged)
    mHistory.endMacro();
  return tChanged;
}

/** Store both mapping snapshots so
 * Auto-match is a single action and redo never recomputes color distances.
 * Local paint overrides and the current spool colors remain independent. */
class Comparison::MappingCommand : public QUndoCommand
{
  Comparison &mView;
  const Mapping mBefore;
  const Mapping mAfter;

  void apply(const Mapping &aMap)
  {
    mView.mMap = aMap;
    mView.mColorsDirty = true;
    mView.update();
    emit mView.mappingChanged();
  }

public:
  MappingCommand(Comparison &aView, const Mapping &aNew, const QString &aDescription)
      : QUndoCommand(aDescription), mView(aView), mBefore(aView.mMap), mAfter(aNew)
  {
  }

  void undo() override { apply(mBefore); }
  void redo() override { apply(mAfter); }
};

void Comparison::changeMapping(const Mapping &aNew, const QString &aDescription)
{
  // A no-op must preserve the redo branch.
  if (aNew != mMap)
    mHistory.push(new MappingCommand(*this, aNew, aDescription));
}

void Comparison::resetView()
{
  mSettle.stop();
  mYaw = -.29f;
  mTilt = mExtent.z() > qMax(mExtent.x(),mExtent.y()) ? .14f : .79f;
  mZoom = 1;
  mPan = QPointF();
  mDirty = true;
  update();
}
namespace
{
using Point = QVector3D;
struct Camera
{
  Point right, up, eye, center;
  float scale, x, y;
  float projectY(const Point &aPoint) const
  {
    return y - Point::dotProduct(aPoint - center, up) * scale;
  }
  Point project(const Point &aPoint, float aY) const
  {
    Point v = aPoint - center;
    return Point(x + Point::dotProduct(v, right) * scale, aY,
                 Point::dotProduct(v, eye));
  }
};
int clipped(float aValue, int aMax) { return int(qBound(0.f, aValue, float(aMax))); }

const int MaxBands = 6;

/** Avoid thread startup and repeated vertex reads on fine, low-overdraw
 * meshes. Sample projected bounding boxes to estimate work per frame. */
int rasterBands(const Camera &aCamera, const QVector<Face> &aFaces, int aWidth, int aHeight)
{
  int tCount = 1;
  if (aFaces.size() >= 4096 && aHeight >= 96)
  {
    const int tStep = int(aFaces.size() / 256);
    double tArea = 0;
    for (int i = 0; i < aFaces.size(); i += tStep)
    {
      const Face &f = aFaces.at(i);
      const Point a = aCamera.project(f.a, aCamera.projectY(f.a));
      const Point b = aCamera.project(f.b, aCamera.projectY(f.b));
      const Point c = aCamera.project(f.c, aCamera.projectY(f.c));
      const float x = qMin(float(aWidth), qMax(a.x(), qMax(b.x(), c.x()))) -
                      qMax(0.f, qMin(a.x(), qMin(b.x(), c.x())));
      const float y = qMin(float(aHeight), qMax(a.y(), qMax(b.y(), c.y()))) -
                      qMax(0.f, qMin(a.y(), qMin(b.y(), c.y())));
      tArea += qMax(0.f, x) * qMax(0.f, y);
    }
    if (tArea * tStep > 8000000.0 && tArea > 64 * 256)
      tCount = qBound(1, QThread::idealThreadCount(), MaxBands);
  }
  return tCount;
}

/** Read immutable geometry only. No worker accesses a Qt widget. */
void rasterRows(const QVector<Face> &tFaces, const Camera &tCam, Point light, int w, int h,
                int aFirst, int aEnd, float *tDepth, quint32 *tPixels)
{
  int tFace = 0;
  for (const Face &f : tFaces)
  {
    ++tFace;
    if ((tFace % 1024) == 0 && QThread::currentThread()->isInterruptionRequested())
      return;
    const float ya = tCam.projectY(f.a);
    const float yb = tCam.projectY(f.b);
    const float yd = tCam.projectY(f.c);
    const int y0 = qMax(aFirst, clipped(qMin(ya, qMin(yb, yd)), h));
    const int y1 = qMin(aEnd, clipped(qMax(ya, qMax(yb, yd)) + 1, h));
    if (y0 >= y1)
      continue;
    Point a = tCam.project(f.a, ya), b = tCam.project(f.b, yb), d = tCam.project(f.c, yd);
    Point u = b - a, v = d - a;
    float det = u.x() * v.y() - v.x() * u.y();
    if (std::abs(det) < 1e-7f)
      continue;
    int x0 = clipped(qMin(a.x(), qMin(b.x(), d.x())), w);
    int x1 = clipped(qMax(a.x(), qMax(b.x(), d.x())) + 1, w);
    if (x0 >= x1)
      continue;
    Point n = Point::normal(f.a, f.b, f.c);
    if (Point::dotProduct(n, tCam.eye) < 0)
      n = -n;
    int shade = qBound(0, int(155 + 96 * Point::dotProduct(n, light)), 255);
    quint32 pixel = (quint32(tFace) << 8) | qMax(1, shade);
    float inv = 1 / det;
    // Thin, diagonal triangles can have enormous bounding rectangles.
    // Limit each scanline to the two intersecting edges, retaining the
    // barycentric test for coverage, edge tolerance and exact picking.
    const bool tClip = x1 - x0 > 12 && y1 - y0 > 2;
    Point low = a, mid = b, high = d;
    if (tClip)
    {
      if (low.y() > mid.y())
        qSwap(low, mid);
      if (mid.y() > high.y())
        qSwap(mid, high);
      if (low.y() > mid.y())
        qSwap(low, mid);
    }
    for (int y = y0; y < y1; ++y)
    {
      float dy = y + .5f - a.y();
      int first = x0, last = x1;
      if (tClip)
      {
        const float row = y + .5f;
        if (row < low.y() || row > high.y())
          continue;
        const Point &end = (row < mid.y() || mid.y() == high.y()) ? low : high;
        float xA = low.x() + (row - low.y()) * (high.x() - low.x()) / (high.y() - low.y());
        float xB = mid.x();
        if (end.y() != mid.y())
          xB += (row - mid.y()) * (end.x() - mid.x()) / (end.y() - mid.y());
        first = qMax(x0, clipped(qMin(xA, xB) - 1, w));
        last = qMin(x1, clipped(qMax(xA, xB) + 2, w));
      }
      for (int x = first; x < last; ++x)
      {
        float dx = x + .5f - a.x();
        float l = (dx * v.y() - dy * v.x()) * inv, r = (dy * u.x() - dx * u.y()) * inv;
        if (l < -.00001f || r < -.00001f || l + r > 1.00001f)
          continue;
        float z = a.z() + l * u.z() + r * v.z();
        int k = y * w + x;
        if (z > tDepth[k])
        {
          tDepth[k] = z;
          tPixels[k] = pixel;
        }
      }
    }
  }
}
} // namespace
/** Offscreen CPU render for missing slicer previews. Fit the actual projected
 * vertices to keep tall and wide plates legible. No widget or GPU context. */
QImage Comparison::thumbnail(const Scene &aScene, const Palette &aColors)
{
  if (aScene.faces.isEmpty())
    return QImage();
  const int w = 480, h = 300;
  const Point tEye = Point(.36f,-1.f,.86f).normalized();
  const Point tRight = Point::crossProduct(Point(0,0,1),tEye).normalized();
  const Point tUp = Point::crossProduct(tEye,tRight);
  Camera tCam = {tRight,tUp,tEye,aScene.faces.first().a,1,0,0};
  float tLeft = 0, tRightEdge = 0, tTop = 0, tBottom = 0;
  int tIndex = 0;
  for (const Face &tFace : aScene.faces)
  {
    if ((++tIndex % 4096) == 0 && QThread::currentThread()->isInterruptionRequested())
      return QImage();
    for (const Point &p : {tFace.a,tFace.b,tFace.c})
    {
      const float x = Point::dotProduct(p-tCam.center,tRight);
      const float y = tCam.projectY(p);
      tLeft = qMin(x,tLeft);
      tRightEdge = qMax(x,tRightEdge);
      tTop = qMin(y,tTop);
      tBottom = qMax(y,tBottom);
    }
  }
  tCam.scale = .92f*qMin(w/qMax(.0001f,tRightEdge-tLeft), h/qMax(.0001f,tBottom-tTop));
  tCam.x = (w-(tLeft+tRightEdge)*tCam.scale)*.5f;
  tCam.y = (h-(tTop+tBottom)*tCam.scale)*.5f;
  QVector<quint32> tPixels(w*h,0);
  QVector<float> tDepth(w*h,-std::numeric_limits<float>::infinity());
  const Point tLight = (tEye*.55f+tUp*.78f-tRight*.35f).normalized();
  rasterRows(aScene.faces,tCam,tLight,w,h,0,h,tDepth.data(),tPixels.data());
  QImage tImage(w,h,QImage::Format_ARGB32);
  tImage.fill(Qt::transparent);
  bool tVisible = false;
  for (int y = 0; y < h; ++y)
  {
    QRgb *tRow = reinterpret_cast<QRgb *>(tImage.scanLine(y));
    for (int x = 0; x < w; ++x)
    {
      const quint32 tPixel = tPixels.at(y*w+x);
      if (!tPixel)
        continue;
      tVisible = true;
      QColor tColor = aColors.value(aScene.faces.at(int(tPixel>>8)-1).tool);
      if (!tColor.isValid())
        tColor = QColor("#abb8ca");
      const int s = tPixel & 255;
      tRow[x] = qRgb(tColor.red()*s/255,tColor.green()*s/255,tColor.blue()*s/255);
    }
  }
  return tVisible ? tImage : QImage();
}

/** Rasterize once. Store the visible source ID and light level per pixel
 * so palette and dropdown changes never need to traverse the mesh. */
void Comparison::render(QSize aSize, float aScale)
{
  QElapsedTimer tTime;
  tTime.start();
  int w = aSize.width(), h = aSize.height();
  mPixels.resize(w * h);
  quint32 *tPixels = mPixels.data();
  float c = std::cos(mYaw), s = std::sin(mYaw), ct = std::cos(mTilt), st = std::sin(mTilt);
  Camera tCam = {
      Point(c, s, 0), Point(-s * st, c * st, ct), Point(s * ct, -c * ct, st), mCenter, 1, 0, 0};
  // Fit both panes identically for the current orientation.
  float halfX = .001f * mRadius, halfY = halfX;
  for (int i = 0; i < 3; ++i)
  {
    halfX += std::abs(tCam.right[i]) * mExtent[i];
    halfY += std::abs(tCam.up[i]) * mExtent[i];
  }
  tCam.scale = .46f * qMin(w / halfX, h / halfY) * mZoom;
  tCam.x = w * .5f + float(mPan.x()) * aScale;
  tCam.y = h * .5f + float(mPan.y()) * aScale;
  Point light = (tCam.eye * .55f + tCam.up * .78f - tCam.right * .35f).normalized();
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
  mUsingGpu = mGpu.draw(mScene.faces, aSize, mCenter, tCam.right, tCam.up, tCam.eye,
                        light, tCam.scale, tCam.x, tCam.y, mRadius, tPixels);
#endif
  if (!mUsingGpu)
  {
    std::fill_n(tPixels, w * h, 0u);
    QVector<float> depth(w * h, -std::numeric_limits<float>::infinity());
    float *tDepth = depth.data();
    // Each job owns disjoint rows of both buffers. Keeping face order
    // within each strip preserves the original depth tie and picking rules.
    const int tBands = rasterBands(tCam, mScene.faces, w, h);
    std::future<void> tJobs[MaxBands - 1];
    for (int i = 1; i < tBands; ++i)
      tJobs[i - 1] = std::async(std::launch::async | std::launch::deferred, rasterRows,
                                std::cref(mScene.faces), std::cref(tCam), light, w, h, i * h / tBands,
                                (i + 1) * h / tBands, tDepth, tPixels);
    rasterRows(mScene.faces, tCam, light, w, h, 0, h / tBands, tDepth, tPixels);
    for (int i = 1; i < tBands; ++i)
      tJobs[i - 1].get();
  }
  // Record the final frontmost faces once per camera position.
  // Subsequent palette and selection changes skip all hidden geometry.
  mStyles.resize(mScene.faces.size() + 1);
  mStyles[0] = FaceStyle{0, 0, false};
  mVisibleFaces.clear();
  QBitArray seen(mStyles.size());
  seen.setBit(0);
  for (int k = 0; k < w * h; ++k)
  {
    const int id = int(tPixels[k] >> 8);
    if (!seen.testBit(id))
    {
      seen.setBit(id);
      mVisibleFaces.append(id);
    }
  }
  mLeft = QImage(aSize, QImage::Format_ARGB32_Premultiplied);
  mRight = QImage(aSize, QImage::Format_ARGB32_Premultiplied);
  // Adapt only the moving image. Picking and settled images always use 2x.
  if (aScale == 2)
    mMotionScale = tTime.elapsed() > 150 ? .5f : 1.f;
  else
    mSettle.start(160);
  mDirty = false;
  mColorsDirty = true;
}
/** Selection is independent of color. A printer selection groups all its sources. */
void Comparison::selectTool(int aNumber, bool aPrinter)
{
  mPart.clear();
  mSeed = -1;
  mSelected = aNumber;
  mPrinter = aNumber && aPrinter;
  mColorsDirty = true;
  update();
  emit toolSelected(mSelected, mPrinter);
}

void Comparison::setPartMode(bool aEnabled)
{
  mPartMode = aEnabled;
  selectTool(0, false);
}
int Comparison::destination(int aFace) const
{
  const Face &f = mScene.faces.at(aFace);
  return mEdits.value(f.leaf, mMap.value(f.tool));
}
void Comparison::refreshTargets()
{
  mLocalTargets.clear();
  if (!mEdits.isEmpty())
    for (const Face &f : static_cast<const Scene &>(mScene).faces)
      if (mEdits.contains(f.leaf))
        mLocalTargets[f.tool].insert(mEdits.value(f.leaf));
  mColorsDirty = true;
  update();
  emit partEditsChanged(!mEdits.isEmpty());
}
QSet<int> Comparison::targetsFor(int aSource) const
{
  QSet<int> tResult = mLocalTargets.value(aSource);
  tResult.insert(mMap.value(aSource));
  return tResult;
}
/** One user action, stored as ranges of changed paint leaves. Zero means
 * follow the current source dropdown, even if it changed after the edit. */
class Comparison::PartCommand : public QUndoCommand
{
  struct Range
  {
    int first, last, before, after;
  };
  Comparison &mView;
  QVector<Range> mRanges;

  void apply(bool aForward)
  {
    for (const Range &tRange : mRanges)
    {
      const int tTool = aForward ? tRange.after : tRange.before;
      for (int i = tRange.first; i <= tRange.last; ++i)
      {
        if (tTool)
          mView.mEdits.insert(i, tTool);
        else
          mView.mEdits.remove(i);
      }
    }
    mView.refreshTargets();
  }

public:
  explicit PartCommand(Comparison &aView, int aTarget) : mView(aView)
  {
    setText(aTarget ? QString("part assignment to T%1").arg(aTarget)
                    : QString("reset of all part assignments"));
    for (int i = 0; i < aView.mScene.faces.size(); ++i)
    {
      if (aTarget && !aView.mPart.testBit(i))
        continue;
      const Face &f = aView.mScene.faces.at(i);
      const int tOld = aView.mEdits.value(f.leaf);
      const int tNew = aTarget == aView.mMap.value(f.tool) ? 0 : aTarget;
      if (tOld == tNew)
        continue;
      if (!mRanges.isEmpty() && mRanges.last().last + 1 == f.leaf &&
          mRanges.last().before == tOld && mRanges.last().after == tNew)
        mRanges.last().last = f.leaf;
      else
        mRanges.append(Range{f.leaf, f.leaf, tOld, tNew});
    }
  }

  bool empty() const { return mRanges.isEmpty(); }
  void undo() override { apply(false); }
  void redo() override { apply(true); }
};

void Comparison::assignPart(int aTarget)
{
  if (hasPart() && aTarget >= 1 && aTarget <= mRack.size()+mMixes.size())
  {
    PartCommand *tChange = new PartCommand(*this, aTarget);
    // Pushing even an empty command would discard a valid redo branch.
    if (tChange->empty())
      delete tChange;
    else
      mHistory.push(tChange);
  }
}
void Comparison::clearParts()
{
  if (!mEdits.isEmpty())
    mHistory.push(new PartCommand(*this, 0));
  selectTool(0, false);
}

void Comparison::recolor()
{
  // Cache the destination and highlight once per face instead of hashing per pixel.
  // Compact source IDs for lookup. A sparse source such as tool 150
  // must not index the physical colors or allocate 150 swatches.
  QHash<int, int> tSlots;
  QVector<QColor> tPalette(1);
  for (int tId : mVisibleTools)
  {
    if (tId > 0)
    {
      tSlots.insert(tId, tPalette.size());
      tPalette.append(mSource.value(tId));
    }
  }
  const Palette tTargets = ColorMix::destinations(mRack,mMixes);
  FaceStyle *styles = mStyles.data();
  for (int id : static_cast<const QVector<int> &>(mVisibleFaces))
  {
    const Face &face = mScene.faces.at(id - 1);
    FaceStyle &style = styles[id];
    style.source = tSlots.value(face.tool);
    const int tTarget = destination(id - 1);
    style.target = tTarget > 0 && tTarget <= tTargets.size()
                       ? quint8(tTarget) : 0;
    style.active = hasPart() ? mPart.testBit(id - 1)
                             : (mSelected && (mPrinter ? style.target : face.tool) == mSelected);
  }
  QVector<QRgb> lut[2][2];
  for (int j = 0; j < 2; ++j)
    for (int dim = 0; dim < 2; ++dim)
    {
      const int tCount = j ? int(tTargets.size()) + 1 : int(tPalette.size());
      lut[j][dim].resize(tCount * 256);
      for (int i = 0; i < tCount; ++i)
      {
        QColor color = j ? tTargets.value(i) : tPalette.at(i);
        if (!color.isValid())
          color = QColor("#a4b0be");
        if (dim)
        {
          // Keep the original hues visible for whole-color comparisons.
          // Part isolation still uses the high-contrast neutral backdrop.
          if (hasPart())
          {
            const int gray = 55 + qGray(color.rgb()) / 4;
            color = QColor(gray, gray + 6, gray + 15);
          }
          else
            color = color.darker(135);
        }
        for (int s = 0; s < 256; ++s)
          lut[j][dim][i * 256 + s] =
              s ? qRgb(color.red() * s / 255, color.green() * s / 255, color.blue() * s / 255)
                : 0;
      }
    }
  QRgb *left = reinterpret_cast<QRgb *>(mLeft.bits()),
       *right = reinterpret_cast<QRgb *>(mRight.bits());
  const int w = mLeft.width();
  for (int i = 0; i < mPixels.size(); ++i)
  {
    int id = mPixels.at(i) >> 8;
    int shade = mPixels.at(i) & 255;
    int source = styles[id].source;
    int dim = mSelected && !styles[id].active;
    left[i] = lut[0][dim][source * 256 + shade];
    right[i] = lut[1][dim][styles[id].target * 256 + shade];
    if (styles[id].active)
    {
      bool edge = i < 2 * w || i >= mPixels.size() - 2 * w || i % w < 2 || i % w >= w - 2;
      if (!edge)
        for (int d : {-2, 2, -2 * w, 2 * w, -1, 1, -w, w})
          if (!styles[mPixels.at(i + d) >> 8].active)
          {
            edge = true;
            break;
          }
      if (edge)
        left[i] = right[i] = qRgb(64, 255, 220);
    }
  }
  mColorsDirty = false;
}
bool Comparison::hasUnknown() const
{
  bool unknown = mVisibleTools.contains(0);
  for (int i : mVisibleTools)
    unknown |= !mSource.value(i).isValid();
  return unknown;
}

QRect Comparison::paneRect(int aPane) const
{
  int w = (width() - 8) / 2;
  return QRect(aPane * (w + 8), 34, w, height() - 36 - (hasUnknown() ? 22 : 4));
}

/** Read the frontmost tool, using exactly the same projection as painting. */
/** Read the last settled frame. Hovering must never trigger a render. */
int Comparison::visibleFace(const QPoint &aPosition, bool aRight) const
{
  const QRect tArea = paneRect(aRight ? 1 : 0);
  const QSize tSize = tArea.size() * 2;
  if (mDirty || mScene.faces.isEmpty() || !tArea.contains(aPosition) ||
      mLeft.size() != tSize || mPixels.size() != tSize.width()*tSize.height())
    return -1;
  const QPoint tLocal = (aPosition - tArea.topLeft()) * 2;
  const int tOffset = tLocal.y() * tSize.width() + tLocal.x();
  for (int k : {0, 1, tSize.width(), tSize.width() + 1})
  {
    const int tFace = int(mPixels.at(tOffset + k) >> 8) - 1;
    if (tFace >= 0 && tFace < mScene.faces.size())
      return tFace;
  }
  return -1;
}

void Comparison::pick(const QPoint &aPosition)
{
  const bool tRight = paneRect(1).contains(aPosition);
  const QRect tArea = paneRect(tRight ? 1 : 0);
  if (!mScene.faces.isEmpty() && tArea.contains(aPosition))
  {
    mSettle.stop();
    const QSize tSize = tArea.size() * 2;
    if (mDirty || mLeft.size() != tSize)
      render(tSize);
  }
  const int tFace = visibleFace(aPosition,tRight);
  const int tId = tFace >= 0 ? mScene.faces.at(tFace).tool : 0;
  selectTool(tRight && tFace >= 0 ? destination(tFace) : tId, tRight);
  // Only the original pane can supply a face for a part assignment.
  if (!tRight && tId && mMap.contains(tId))
  {
    if (mPartMode)
    {
      mPart = mPartIndex.select(mScene, tFace);
      if (mPart.isEmpty())
      {
        selectTool(0, false);
        emit sharedMesh();
        return;
      }
      mSeed = tFace;
      mColorsDirty = true;
      update();
    }
    emit originalPicked(tId);
  }
}

/** Project the world axes with the same orientation as the preview camera. */
void Comparison::drawAxes(QPainter &p, QPoint center) const
{
  const float c = std::cos(mYaw), s = std::sin(mYaw);
  const float ct = std::cos(mTilt), st = std::sin(mTilt);
  const QPointF axes[] = {QPointF(c,s*st), QPointF(s,-c*st), QPointF(0,-ct)};
  p.save();
  p.translate(center);
  p.setPen(QColor("#bfc0c4"));
  QFont label = font();
  label.setPixelSize(12);
  p.setFont(label);
  for (int i=0; i<3; ++i)
  {
    QPointF a = axes[(i+1)%3], b = axes[(i+2)%3];
    for (int j : {-1,1})
      for (int k : {-1,1})
      {
        QPointF corner = a*j + b*k;
        p.drawLine((corner-axes[i])*13, (corner+axes[i])*13);
      }
    const double length = std::hypot(axes[i].x(), axes[i].y());
    if (length < .12)
      continue;
    QPointF pos = axes[i]*(34/length);
    p.drawText(QRectF(pos.x()-6,pos.y()-7,12,14),Qt::AlignCenter,QString("XYZ").mid(i,1));
  }
  p.restore();
}

void Comparison::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  int w = paneRect(0).width();
  int h = paneRect(0).height();
  bool unknown = hasUnknown();
  if (w < 5 || h < 5)
    return;
  if (!mScene.faces.isEmpty())
  {
    const float scale = mSettle.isActive() ? mMotionScale : 2.f;
    QSize size(qRound(w * scale), qRound(h * scale));
    if (mDirty || mLeft.size() != size)
      render(size, scale);
    if (mColorsDirty)
      recolor();
  }
  // Rasterize the floor once per resize so both panes share identical pixels.
  if (mBackdrop.size() != QSize(w,height()))
  {
    mBackdrop = QImage(w,height(),QImage::Format_RGB32);
    QPainter grid(&mBackdrop);
    grid.setRenderHint(QPainter::Antialiasing);
    QLinearGradient bg(0, 0, 0, height());
    bg.setColorAt(0, QColor("#101216"));
    bg.setColorAt(.65, QColor("#1e2025"));
    bg.setColorAt(1, QColor("#33353a"));

    grid.setClipRect(0,0,w,height());
    grid.fillRect(QRect(0,0,w,height()),bg);
    QLinearGradient fade(0,height()*.62,0,height());
    fade.setColorAt(0, QColor(240,240,250,0));
    fade.setColorAt(1, QColor(240,240,250,72));
    grid.setPen(QPen(QBrush(fade),1));
    for (int i = -18; i <= 18; ++i)
      grid.drawLine(QPointF(w*.5+i*w*.018,height()*.62), QPointF(w*.5+i*w*.115,height()));
    for (int i = 0; i < 12; ++i)
    {
      int y = qRound(height()*(.62+.012*i+.002*i*i));
      grid.drawLine(0,y,w,y);
    }

  }
  p.fillRect(rect(), QColor("#17191c"));
  p.setPen(QColor("#858588"));
  p.drawLine(w+4,0,w+4,height());
  for (int j = 0; j < 2; ++j)
  {
    int x = j * (w + 8);
    p.drawImage(x,0,mBackdrop);
    if (w > 380 && height() > 250)
      drawAxes(p, QPoint(x+w-51,78));
    QFont title = font();
    title.setPixelSize(20);
    title.setBold(true);
    p.setFont(title);
    p.setPen(Qt::white);
    const QString label = j ? "Mapped" : "Original";
    p.drawText(QRect(x+48,2,w-50,32), Qt::AlignVCenter | Qt::AlignLeft, label);
    int tag = x + 62 + p.fontMetrics().boundingRect(label).width();
    p.setBrush(QColor("#37383a"));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(tag,6,69,24,8,8);
    title.setPixelSize(14);
    p.setFont(title);
    p.setPen(QColor("#dddde0"));
    p.drawText(QRect(tag,6,69,24),Qt::AlignCenter,j ? (mRack.size() == 1 ? QString("1 tool") : QString("%1 tools").arg(mRack.size()))
                 : QString("3MF"));
    p.save();
    p.translate(x+27,18);
    p.setPen(QPen(j ? QColor("#ff6900") : QColor(Qt::white),2));
    p.setBrush(Qt::NoBrush);
    p.drawPolygon(QPolygon() << QPoint(0,-12) << QPoint(11,-6) << QPoint(11,6)
                             << QPoint(0,12) << QPoint(-11,6) << QPoint(-11,-6));
    p.drawPolyline(QPolygon() << QPoint(-11,-6) << QPoint(0,0) << QPoint(11,-6));
    p.drawLine(0,0,0,12);
    p.restore();
    if (mSelected)
    {
      p.setPen(QColor("#ff842b"));
      QString tTitle = mPrinter ? "Tool %1" : "Source %1";
      int tNumber = mSelected;
      if (j && !mPrinter)
      {
        tTitle = "Tool %1";
        tNumber = hasPart() ? partTarget() : mMap.value(mSelected);
        if (!tNumber)
          tTitle = "Choose tool";
        else if (!hasPart() && targetsFor(mSelected).size() > 1)
          tTitle = "Multiple tools";
      }
      p.drawText(QRect(x + 12, 2, w - 26, 32), Qt::AlignRight | Qt::AlignVCenter,
                 tTitle.contains("%1") ? tTitle.arg(tNumber) : tTitle);
    }
    p.setFont(font());
    p.setPen(QColor("#bdc9d6"));
    if (mScene.faces.isEmpty())
      p.drawText(QRect(x + 10, 32, w - 20, h), Qt::AlignCenter | Qt::TextWordWrap,
                 mScene.warning.isEmpty() ? "Open a 3MF project to preview" : mScene.warning);
    else
    {
      p.drawImage(paneRect(j), j ? mRight : mLeft);
      if (unknown && (!j || mVisibleTools.contains(0)))
        p.drawText(QRect(x, height() - 24, w, 22), Qt::AlignCenter,
                   j ? "Inherited tool shown in gray"
                     : "Unknown or inherited colors appear gray");
    }
  }
  if (mFirstPaintPending)
  {
    p.end();
    mFirstPaintPending = false;
    emit previewsPainted();
  }
}
void Comparison::mousePressEvent(QMouseEvent *e)
{
  mPress = e->pos();
  mLast = mPress;
  mClick = e->button() == Qt::LeftButton && !(e->modifiers() & Qt::ShiftModifier);
  setCursor(Qt::ClosedHandCursor);
}
void Comparison::mouseReleaseEvent(QMouseEvent *e)
{
  if (mClick && e->button() == Qt::LeftButton &&
      (e->pos() - mPress).manhattanLength() < QApplication::startDragDistance())
    pick(e->pos());
  mClick = false;
  setCursor(Qt::OpenHandCursor);
}
void Comparison::mouseDoubleClickEvent(QMouseEvent *)
{
  selectTool(0, false);
  resetView();
}
/** A stationary camera always gets the supersampled preview. */
void Comparison::settle() { update(); }
void Comparison::mouseMoveEvent(QMouseEvent *e)
{
  if (mClick && (e->pos() - mPress).manhattanLength() < QApplication::startDragDistance())
    return;
  mClick = false;
  QPointF delta = QPointF(e->pos()) - mLast;
  mLast = e->pos();
  if (mPanMode || (e->buttons() & Qt::RightButton) || (e->modifiers() & Qt::ShiftModifier))
    mPan += delta;
  else
  {
    mYaw -= float(delta.x()) * .012f;
    mTilt = qBound(-1.570796f, mTilt + float(delta.y()) * .012f, 1.570796f);
  }
  mSettle.start(160);
  mDirty = true;
  update();
}
void Comparison::wheelEvent(QWheelEvent *e)
{
  zoomBy(e->angleDelta().y() / 120.);
  e->accept();
}
void Comparison::zoomBy(double steps)
{
  float old = mZoom;
  mZoom = qBound(.2f, mZoom * float(std::pow(1.15, steps)), 12.f);
  mPan *= mZoom / old;
  mSettle.start(160);
  mDirty = true;
  update();
}

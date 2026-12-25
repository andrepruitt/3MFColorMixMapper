// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/**
 * @file Comparison.cpp
 * @brief Render two color interpretations of a shared visible surface.
 *
 * Follow paintEvent() to render() when the viewpoint changes. The platform renderer or CPU rasterizer
 * writes a packed visibility buffer. recolor() uses each visible sample to produce both original and
 * mapped colors. A palette edit can reuse the depth result.
 *
 * Picking reads the same face identifiers. A local selection becomes an edit when the command
 * code in ComparisonHistory.cpp translates the selected faces to paint leaves.
 */

#include "ColorMix.hpp"
#include "Comparison.hpp"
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

namespace ColorMapper
{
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
   if (!mScene.mFaces.isEmpty())
   {
      QVector3D tLo = mScene.mFaces.constFirst().mA, tHi = tLo;
      for (const Face &tF : static_cast<const Scene &>(mScene).mFaces)
      {
         mVisibleTools.insert(tF.mTool);
         for (const QVector3D &tV : {tF.mA, tF.mB, tF.mC})
         {
            for (int tK = 0; tK < 3; ++tK)
            {
               tLo[tK] = qMin(tLo[tK], tV[tK]);
               tHi[tK] = qMax(tHi[tK], tV[tK]);
            }
         }
      }
      mCenter = (tHi + tLo) * .5f;
      mExtent = (tHi - tLo) * .5f;
      mRadius = qMax(.000001f, (tHi - tLo).length() * .5f);
   }
   resetView();
}
OpticalWeights Comparison::optics() const
{
   if (!mUseOptics)
   {
      return OpticalWeights();
   }
   return mOptics.weights(mRack, mProfiles.mPrinters.isEmpty() ? QJsonObject()
                                                               : mProfiles.mPrinters.at(mProfiles.mActive).mFilaments);
}
void Comparison::setOptics(const FilamentOptics &aInput, bool aEnabled)
{
   mUseOptics = aEnabled;
   mOptics = aInput;
   mColorsDirty = true;
   update();
}
void Comparison::setLayerPreview(LayerPreview::Mode aMode, double aHeight, int aAxis)
{
   mLayers.configure(aMode, aHeight, aAxis);
   mColorsDirty = true;
   update();
}

OpticalWeights Comparison::previewWeights() const
{
   if (mLayers.mode() != LayerPreview::Realistic || !mUseOptics)
   {
      return optics();
   }
   FilamentOptics tPreview = mOptics;
   tPreview.mHeight = mLayers.height();
   return tPreview.weights(mRack, mProfiles.mPrinters.isEmpty() ? QJsonObject()
                                    : mProfiles.mPrinters.at(mProfiles.mActive).mFilaments);
}

void Comparison::setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap)
{
   mSource = aSource;
   mRack = aRack;
   mMap = aMap;
   mColorsDirty = true;
   update();
}

void Comparison::resetView()
{
   mSettle.stop();
   mYaw = -.29f;
   mTilt = mExtent.z() > qMax(mExtent.x(), mExtent.y()) ? .14f : .79f;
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
   Point mRight, mUp, mEye, mCenter;
   float mScale, mX, mY;

   //------------------------------------------------------------------------------
   /**
    * @brief Compute screen height first so workers can reject off-band faces.
    *
    * @param aPoint Model-space vertex.
    * @return Vertical coordinate in render pixels.
    */
   //------------------------------------------------------------------------------
   float projectY(const Point &aPoint) const
   {
      return mY - Point::dotProduct(aPoint - mCenter, mUp) * mScale;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Complete an orthographic projection using a cached row.
    *
    * @param aPoint Model-space vertex.
    * @param aY Previously computed projected Y in pixels.
    * @return Screen X and Y with signed depth along the eye vector.
    */
   //------------------------------------------------------------------------------
   Point project(const Point &aPoint, float aY) const
   {
      Point tV = aPoint - mCenter;
      return Point(mX + Point::dotProduct(tV, mRight) * mScale, aY, Point::dotProduct(tV, mEye));
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Clamp the coordinate before converting to an integer pixel bound.
 *
 * @param aValue Projected coordinate.
 * @param aMax Image extent in pixels.
 * @return Pixel boundary in the closed range from zero to the image extent.
 */
//------------------------------------------------------------------------------
int clipped(float aValue, int aMax)
{
   return int(qBound(0.f, aValue, float(aMax)));
}

const int tMaxBands = 6;

//------------------------------------------------------------------------------
/**
 * @brief Avoid thread startup and repeated vertex reads on fine, low-overdraw meshes. Sample projected
 *    bounding boxes to estimate work per frame.
 *
 * @param aCamera Projection and lighting data for this frame.
 * @param aFaces Triangles in scene order.
 * @param aWidth Render width in pixels.
 * @param aHeight Render height in pixels.
 * @return Number of horizontal bands for this frame.
 */
//------------------------------------------------------------------------------
int rasterBands(const Camera &aCamera, const QVector<Face> &aFaces, int aWidth, int aHeight)
{
   int tCount = 1;
   if (aFaces.size() >= 4096 && aHeight >= 96)
   {
      const int tStep = int(aFaces.size() / 256);
      double tArea = 0;
      for (int tI = 0; tI < aFaces.size(); tI += tStep)
      {
         const Face &tF = aFaces.at(tI);
         const Point tA = aCamera.project(tF.mA, aCamera.projectY(tF.mA));
         const Point tB = aCamera.project(tF.mB, aCamera.projectY(tF.mB));
         const Point tC = aCamera.project(tF.mC, aCamera.projectY(tF.mC));
         const float tX =
             qMin(float(aWidth), qMax(tA.x(), qMax(tB.x(), tC.x()))) - qMax(0.f, qMin(tA.x(), qMin(tB.x(), tC.x())));
         const float tY =
             qMin(float(aHeight), qMax(tA.y(), qMax(tB.y(), tC.y()))) - qMax(0.f, qMin(tA.y(), qMin(tB.y(), tC.y())));
         tArea += qMax(0.f, tX) * qMax(0.f, tY);
      }
      if (tArea * tStep > 8000000.0 && tArea > 64 * 256)
      {
         tCount = qBound(1, QThread::idealThreadCount(), tMaxBands);
      }
   }
   return tCount;
}

//------------------------------------------------------------------------------
/**
 * @brief Order triangle vertices for scanline clipping.
 *
 * @param aLow First vertex, returned with the lowest Y.
 * @param aMid Second vertex, returned with the middle Y.
 * @param aHigh Third vertex, returned with the highest Y.
 */
//------------------------------------------------------------------------------
inline void sortByHeight(Point &aLow, Point &aMid, Point &aHigh)
{
   if (aLow.y() > aMid.y())
   {
      qSwap(aLow, aMid);
   }
   if (aMid.y() > aHigh.y())
   {
      qSwap(aMid, aHigh);
   }
   if (aLow.y() > aMid.y())
   {
      qSwap(aLow, aMid);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Intersect a scanline with the two active triangle edges.
 *
 * @param aY Pixel row in the render target.
 * @param aLow Vertex with the smallest projected Y coordinate.
 * @param aMid Vertex between the two Y extremes.
 * @param aHigh Vertex with the largest projected Y coordinate.
 * @param aW Render width in pixels.
 * @param aFirst Left pixel bound, tightened in place.
 * @param aLast Exclusive right bound, tightened in place.
 * @return False when the scanline misses the triangle.
 */
//------------------------------------------------------------------------------
inline bool clipRow(int aY, const Point &aLow, const Point &aMid, const Point &aHigh, int aW, int &aFirst, int &aLast)
{
   const float tRow = aY + .5f;
   if (tRow < aLow.y() || tRow > aHigh.y())
   {
      return false;
   }
   const Point &tEnd = (tRow < aMid.y() || aMid.y() == aHigh.y()) ? aLow : aHigh;
   float tXA = aLow.x() + (tRow - aLow.y()) * (aHigh.x() - aLow.x()) / (aHigh.y() - aLow.y());
   float tXB = aMid.x();
   if (tEnd.y() != aMid.y())
   {
      tXB += (tRow - aMid.y()) * (tEnd.x() - aMid.x()) / (tEnd.y() - aMid.y());
   }
   aFirst = qMax(aFirst, clipped(qMin(tXA, tXB) - 1, aW));
   aLast = qMin(aLast, clipped(qMax(tXA, tXB) + 2, aW));
   return true;
}

//------------------------------------------------------------------------------
/**
 * @brief Read immutable geometry only. No worker accesses a Qt widget.
 *
 * @param aTFaces Read-only scene triangles.
 * @param aTCam Shared projection for this frame.
 * @param aLight Unit lighting direction.
 * @param aW Render width in pixels.
 * @param aH Render height in pixels.
 * @param aFirst First row in the worker's band, inclusive.
 * @param aEnd First row beyond the band.
 * @param aTDepth Depth buffer updated only within the assigned rows.
 * @param aTPixels Packed face and shade buffer for the same rows.
 */
//------------------------------------------------------------------------------
void rasterRows(const QVector<Face> &aTFaces, const Camera &aTCam, Point aLight, int aW, int aH, int aFirst, int aEnd,
                float *aTDepth, quint32 *aTPixels)
{
   int tFace = 0;
   for (const Face &tF : aTFaces)
   {
      ++tFace;
      if ((tFace % 1024) == 0 && QThread::currentThread()->isInterruptionRequested())
      {
         return;
      }
      const float tYa = aTCam.projectY(tF.mA);
      const float tYb = aTCam.projectY(tF.mB);
      const float tYd = aTCam.projectY(tF.mC);
      const int tY0 = qMax(aFirst, clipped(qMin(tYa, qMin(tYb, tYd)), aH));
      const int tY1 = qMin(aEnd, clipped(qMax(tYa, qMax(tYb, tYd)) + 1, aH));
      if (tY0 >= tY1)
      {
         continue;
      }
      Point tA = aTCam.project(tF.mA, tYa), tB = aTCam.project(tF.mB, tYb), tD = aTCam.project(tF.mC, tYd);
      Point tU = tB - tA, tV = tD - tA;
      float tDet = tU.x() * tV.y() - tV.x() * tU.y();
      if (std::abs(tDet) < 1e-7f)
      {
         continue;
      }
      int tX0 = clipped(qMin(tA.x(), qMin(tB.x(), tD.x())), aW);
      int tX1 = clipped(qMax(tA.x(), qMax(tB.x(), tD.x())) + 1, aW);
      if (tX0 >= tX1)
      {
         continue;
      }
      Point tN = Point::normal(tF.mA, tF.mB, tF.mC);
      if (Point::dotProduct(tN, aTCam.mEye) < 0)
      {
         tN = -tN;
      }
      int tShade = qBound(0, int(155 + 96 * Point::dotProduct(tN, aLight)), 255);
      quint32 tPixel = (quint32(tFace) << 8) | qMax(1, tShade);
      float tInv = 1 / tDet;
      // Thin, diagonal triangles can have enormous bounding rectangles.
      // Limit each scanline to the two intersecting edges, retaining the
      // barycentric test for coverage, edge tolerance and exact picking.
      const bool tClip = tX1 - tX0 > 12 && tY1 - tY0 > 2;
      Point tLow = tA, tMid = tB, tHigh = tD;
      if (tClip)
      {
         sortByHeight(tLow, tMid, tHigh);
      }
      for (int tY = tY0; tY < tY1; ++tY)
      {
         float tDy = tY + .5f - tA.y();
         int tFirst = tX0, tLast = tX1;
         if (tClip)
         {
            if (!clipRow(tY, tLow, tMid, tHigh, aW, tFirst, tLast))
            {
               continue;
            }
         }
         for (int tX = tFirst; tX < tLast; ++tX)
         {
            float tDx = tX + .5f - tA.x();
            float tL = (tDx * tV.y() - tDy * tV.x()) * tInv, tR = (tDy * tU.x() - tDx * tU.y()) * tInv;
            if (tL < -.00001f || tR < -.00001f || tL + tR > 1.00001f)
            {
               continue;
            }
            float tZ = tA.z() + tL * tU.z() + tR * tV.z();
            int tK = tY * aW + tX;
            if (tZ > aTDepth[tK])
            {
               aTDepth[tK] = tZ;
               aTPixels[tK] = tPixel;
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
   if (aScene.mFaces.isEmpty())
   {
      return QImage();
   }
   const int tW = 480, tH = 300;
   const Point tEye = Point(.36f, -1.f, .86f).normalized();
   const Point tRight = Point::crossProduct(Point(0, 0, 1), tEye).normalized();
   const Point tUp = Point::crossProduct(tEye, tRight);
   Camera tCam = {tRight, tUp, tEye, aScene.mFaces.first().mA, 1, 0, 0};
   float tLeft = 0, tRightEdge = 0, tTop = 0, tBottom = 0;
   int tIndex = 0;
   for (const Face &tFace : aScene.mFaces)
   {
      if ((++tIndex % 4096) == 0 && QThread::currentThread()->isInterruptionRequested())
      {
         return QImage();
      }
      for (const Point &tP : {tFace.mA, tFace.mB, tFace.mC})
      {
         const float tX = Point::dotProduct(tP - tCam.mCenter, tRight);
         const float tY = tCam.projectY(tP);
         tLeft = qMin(tX, tLeft);
         tRightEdge = qMax(tX, tRightEdge);
         tTop = qMin(tY, tTop);
         tBottom = qMax(tY, tBottom);
      }
   }
   tCam.mScale = .92f * qMin(tW / qMax(.0001f, tRightEdge - tLeft), tH / qMax(.0001f, tBottom - tTop));
   tCam.mX = (tW - (tLeft + tRightEdge) * tCam.mScale) * .5f;
   tCam.mY = (tH - (tTop + tBottom) * tCam.mScale) * .5f;
   QVector<quint32> tPixels(tW * tH, 0);
   QVector<float> tDepth(tW * tH, -std::numeric_limits<float>::infinity());
   const Point tLight = (tEye * .55f + tUp * .78f - tRight * .35f).normalized();
   rasterRows(aScene.mFaces, tCam, tLight, tW, tH, 0, tH, tDepth.data(), tPixels.data());
   QImage tImage(tW, tH, QImage::Format_ARGB32);
   tImage.fill(Qt::transparent);
   bool tVisible = false;
   for (int tY = 0; tY < tH; ++tY)
   {
      QRgb *tRow = reinterpret_cast<QRgb *>(tImage.scanLine(tY));
      for (int tX = 0; tX < tW; ++tX)
      {
         const quint32 tPixel = tPixels.at(tY * tW + tX);
         if (!tPixel)
         {
            continue;
         }
         tVisible = true;
         QColor tColor = aColors.value(aScene.mFaces.at(int(tPixel >> 8) - 1).mTool);
         if (!tColor.isValid())
         {
            tColor = QColor("#abb8ca");
         }
         const int tS = tPixel & 255;
         tRow[tX] = qRgb(tColor.red() * tS / 255, tColor.green() * tS / 255, tColor.blue() * tS / 255);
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
   int tW = aSize.width(), tH = aSize.height();
   mPixels.resize(tW * tH);
   quint32 *tPixels = mPixels.data();
   float tC = std::cos(mYaw), tS = std::sin(mYaw), tCt = std::cos(mTilt), tSt = std::sin(mTilt);
   Camera tCam = {Point(tC, tS, 0), Point(-tS * tSt, tC * tSt, tCt), Point(tS * tCt, -tC * tCt, tSt), mCenter, 1, 0, 0};
   // Fit both panes identically for the current orientation.
   float tHalfX = .001f * mRadius, tHalfY = tHalfX;
   for (int tI = 0; tI < 3; ++tI)
   {
      tHalfX += std::abs(tCam.mRight[tI]) * mExtent[tI];
      tHalfY += std::abs(tCam.mUp[tI]) * mExtent[tI];
   }
   tCam.mScale = .46f * qMin(tW / tHalfX, tH / tHalfY) * mZoom;
   tCam.mX = tW * .5f + float(mPan.x()) * aScale;
   tCam.mY = tH * .5f + float(mPan.y()) * aScale;
   mLayerCamera.mCenter = mCenter;
   mLayerCamera.mExtent = mExtent;
   mLayerCamera.mRight = tCam.mRight;
   mLayerCamera.mUp = tCam.mUp;
   mLayerCamera.mEye = tCam.mEye;
   mLayerCamera.mScale = tCam.mScale;
   mLayerCamera.mX = tCam.mX;
   mLayerCamera.mY = tCam.mY;
   mLayerCamera.mSamples = aScale;
   Point tLight = (tCam.mEye * .55f + tCam.mUp * .78f - tCam.mRight * .35f).normalized();
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
   mUsingGpu = mGpu.draw(mScene.mFaces, aSize, mCenter, tCam.mRight, tCam.mUp, tCam.mEye, tLight, tCam.mScale, tCam.mX,
                         tCam.mY, mRadius, tPixels);
#endif
   if (!mUsingGpu)
   {
      std::fill_n(tPixels, tW * tH, 0u);
      QVector<float> tDepthBuffer(tW * tH, -std::numeric_limits<float>::infinity());
      float *tDepth = tDepthBuffer.data();
      // Each job owns disjoint rows of both buffers. Keeping face order
      // within each strip preserves the original depth tie and picking rules.
      // Workers traverse the same faces but own disjoint row ranges. No pixel
      // or depth entry is written by two workers, including at band boundaries.
      const int tBands = rasterBands(tCam, mScene.mFaces, tW, tH);
      std::future<void> tJobs[tMaxBands - 1];
      for (int tI = 1; tI < tBands; ++tI)
      {
         tJobs[tI - 1] =
             std::async(std::launch::async | std::launch::deferred, rasterRows, std::cref(mScene.mFaces),
                        std::cref(tCam), tLight, tW, tH, tI * tH / tBands, (tI + 1) * tH / tBands, tDepth, tPixels);
      }
      rasterRows(mScene.mFaces, tCam, tLight, tW, tH, 0, tH / tBands, tDepth, tPixels);
      for (int tI = 1; tI < tBands; ++tI)
      {
         tJobs[tI - 1].get();
      }
   }
   // Record the final frontmost faces once per camera position.
   // Subsequent palette and selection changes skip all hidden geometry.
   mStyles.resize(mScene.mFaces.size() + 1);
   mStyles[0] = FaceStyle{0, 0, false};
   mVisibleFaces.clear();
   QBitArray tSeen(mStyles.size());
   tSeen.setBit(0);
   for (int tK = 0; tK < tW * tH; ++tK)
   {
      const int tId = int(tPixels[tK] >> 8);
      if (!tSeen.testBit(tId))
      {
         tSeen.setBit(tId);
         mVisibleFaces.append(tId);
      }
   }
   mLeft = QImage(aSize, QImage::Format_ARGB32_Premultiplied);
   mRight = QImage(aSize, QImage::Format_ARGB32_Premultiplied);
   // Adapt only the moving image. Picking and settled images always use 2x.
   if (aScale == 2)
   {
      mMotionScale = tTime.elapsed() > 150 ? .5f : 1.f;
   }
   else
   {
      mSettle.start(160);
   }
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
   const Face &tF = mScene.mFaces.at(aFace);
   return mEdits.value(tF.mLeaf, mMap.value(tF.mTool));
}
void Comparison::refreshTargets()
{
   mLocalTargets.clear();
   if (!mEdits.isEmpty())
   {
      for (const Face &tF : static_cast<const Scene &>(mScene).mFaces)
      {
         if (mEdits.contains(tF.mLeaf))
         {
            mLocalTargets[tF.mTool].insert(mEdits.value(tF.mLeaf));
         }
      }
   }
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
//----------------------------------------------------------------------------
/** @brief Precompute normal and dimmed shades for both preview palettes. */
//----------------------------------------------------------------------------
void Comparison::buildShades(QVector<QRgb> (&aLut)[2][2], const Palette &aTargets, const QVector<QColor> &aPalette)
{
   for (int tJ = 0; tJ < 2; ++tJ)
   {
      for (int tDim = 0; tDim < 2; ++tDim)
      {
         const int tCount = tJ ? int(aTargets.size()) + 1 : int(aPalette.size());
         aLut[tJ][tDim].resize(tCount * 256);
         for (int tI = 0; tI < tCount; ++tI)
         {
            QColor tColor = tJ ? aTargets.value(tI) : aPalette.at(tI);
            if (!tColor.isValid())
            {
               tColor = QColor("#a4b0be");
            }
            if (tDim)
            {
               // Keep the original hues visible for whole-color comparisons.
               // Part isolation still uses the high-contrast neutral backdrop.
               if (hasPart())
               {
                  const int tGray = 55 + qGray(tColor.rgb()) / 4;
                  tColor = QColor(tGray, tGray + 6, tGray + 15);
               }
               else
               {
                  tColor = tColor.darker(135);
               }
            }
            for (int tS = 0; tS < 256; ++tS)
            {
               aLut[tJ][tDim][tI * 256 + tS] =
                   tS ? qRgb(tColor.red() * tS / 255, tColor.green() * tS / 255, tColor.blue() * tS / 255) : 0;
            }
         }
      }
   }
}

bool Comparison::selectionEdge(int aIndex, int aWidth) const
{
   if (aIndex < 2 * aWidth || aIndex >= mPixels.size() - 2 * aWidth ||
       aIndex % aWidth < 2 || aIndex % aWidth >= aWidth - 2)
   {
      return true;
   }
   for (int tD : {-2, 2, -2 * aWidth, 2 * aWidth, -1, 1, -aWidth, aWidth})
   {
      if (!mStyles.at(mPixels.at(aIndex + tD) >> 8).mActive)
      {
         return true;
      }
   }
   return false;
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
   const OpticalWeights tWeights = previewWeights();
   const Palette tTargets = ColorMix::destinations(mRack, mMixes, tWeights);
   const bool tLayers = mLayers.enabled();
   if (tLayers)
   {
      mLayers.prepare(mLayerCamera, mRack.size(), mMixes, tWeights);
   }
   FaceStyle *tStyles = mStyles.data();
   for (int tId : static_cast<const QVector<int> &>(mVisibleFaces))
   {
      const Face &tFace = mScene.mFaces.at(tId - 1);
      FaceStyle &tStyle = tStyles[tId];
      tStyle.mSource = tSlots.value(tFace.mTool);
      const int tTarget = destination(tId - 1);
      tStyle.mTarget = tTarget > 0 && tTarget <= tTargets.size() ? quint8(tTarget) : 0;
      tStyle.mActive =
          hasPart() ? mPart.testBit(tId - 1) : (mSelected && (mPrinter ? tStyle.mTarget : tFace.mTool) == mSelected);
   }
   QVector<QRgb> tLut[2][2];
   buildShades(tLut, tTargets, tPalette);
   QRgb *tLeft = reinterpret_cast<QRgb *>(mLeft.bits()), *tRight = reinterpret_cast<QRgb *>(mRight.bits());
   const int tW = mLeft.width();
   for (int tI = 0; tI < mPixels.size(); ++tI)
   {
      // All renderers reserve ID zero for the background. The upper bits hold
      // face index + 1 and the low byte stores brightness. Both panes use this
      // same sample, which keeps object picking aligned after a color edit.
      int tId = mPixels.at(tI) >> 8;
      int tShade = mPixels.at(tI) & 255;
      int tSource = tStyles[tId].mSource;
      int tDim = mSelected && !tStyles[tId].mActive;
      tLeft[tI] = tLut[0][tDim][tSource * 256 + tShade];
      const int tTarget = tStyles[tId].mTarget;
      const QRgb *tMapped = tLut[1][tDim].constData();
      tRight[tI] = tLayers && tTarget
                       ? mLayers.sample(mScene.mFaces.at(tId - 1), tId, tI % tW, tI / tW, tTarget, tShade, tMapped)
                       : tMapped[tTarget * 256 + tShade];
      if (tStyles[tId].mActive && selectionEdge(tI, tW))
      {
         tLeft[tI] = tRight[tI] = qRgb(64, 255, 220);
      }
   }
   mColorsDirty = false;
}
bool Comparison::hasUnknown() const
{
   bool tUnknown = mVisibleTools.contains(0);
   for (int tI : mVisibleTools)
   {
      tUnknown |= !mSource.value(tI).isValid();
   }
   return tUnknown;
}

QRect Comparison::paneRect(int aPane) const
{
   int tW = (width() - 8) / 2;
   return QRect(aPane * (tW + 8), 34, tW, height() - 36 - (hasUnknown() ? 22 : 4));
}

/** Read the frontmost tool, using exactly the same projection as painting. */
/** Read the last settled frame. Hovering must never trigger a render. */
int Comparison::visibleFace(const QPoint &aPosition, bool aRight) const
{
   const QRect tArea = paneRect(aRight ? 1 : 0);
   const QSize tSize = tArea.size() * 2;
   if (mDirty || mScene.mFaces.isEmpty() || !tArea.contains(aPosition) || mLeft.size() != tSize ||
       mPixels.size() != tSize.width() * tSize.height())
   {
      return -1;
   }
   // The settled image uses two samples per axis. Probe the four samples
   // under the pointer so thin edges remain selectable against the background.
   const QPoint tLocal = (aPosition - tArea.topLeft()) * 2;
   const int tOffset = tLocal.y() * tSize.width() + tLocal.x();
   for (int tK : {0, 1, tSize.width(), tSize.width() + 1})
   {
      const int tFace = int(mPixels.at(tOffset + tK) >> 8) - 1;
      if (tFace >= 0 && tFace < mScene.mFaces.size())
      {
         return tFace;
      }
   }
   return -1;
}

void Comparison::pick(const QPoint &aPosition)
{
   const bool tRight = paneRect(1).contains(aPosition);
   const QRect tArea = paneRect(tRight ? 1 : 0);
   if (!mScene.mFaces.isEmpty() && tArea.contains(aPosition))
   {
      mSettle.stop();
      const QSize tSize = tArea.size() * 2;
      if (mDirty || mLeft.size() != tSize)
      {
         render(tSize);
      }
   }
   const int tFace = visibleFace(aPosition, tRight);
   const int tId = tFace >= 0 ? mScene.mFaces.at(tFace).mTool : 0;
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
void Comparison::drawAxes(QPainter &aP, QPoint aCenter) const
{
   const float tC = std::cos(mYaw), tS = std::sin(mYaw);
   const float tCt = std::cos(mTilt), tSt = std::sin(mTilt);
   const QPointF tAxes[] = {QPointF(tC, tS * tSt), QPointF(tS, -tC * tSt), QPointF(0, -tCt)};
   aP.save();
   aP.translate(aCenter);
   aP.setPen(QColor("#bfc0c4"));
   QFont tLabel = font();
   tLabel.setPixelSize(12);
   aP.setFont(tLabel);
   for (int tI = 0; tI < 3; ++tI)
   {
      QPointF tA = tAxes[(tI + 1) % 3], tB = tAxes[(tI + 2) % 3];
      for (int tJ : {-1, 1})
      {
         for (int tK : {-1, 1})
         {
            QPointF tCorner = tA * tJ + tB * tK;
            aP.drawLine((tCorner - tAxes[tI]) * 13, (tCorner + tAxes[tI]) * 13);
         }
      }
      const double tLength = std::hypot(tAxes[tI].x(), tAxes[tI].y());
      if (tLength < .12)
      {
         continue;
      }
      QPointF tPos = tAxes[tI] * (34 / tLength);
      aP.drawText(QRectF(tPos.x() - 6, tPos.y() - 7, 12, 14), Qt::AlignCenter, QString("XYZ").mid(tI, 1));
   }
   aP.restore();
}

//----------------------------------------------------------------------------
/** @brief Cache the common floor grid until the preview size changes. */
//----------------------------------------------------------------------------
void Comparison::prepareBackdrop(int aWidth)
{
   // Rasterize the floor once per resize so both panes share identical pixels.
   if (mBackdrop.size() != QSize(aWidth, height()))
   {
      mBackdrop = QImage(aWidth, height(), QImage::Format_RGB32);
      QPainter tGrid(&mBackdrop);
      tGrid.setRenderHint(QPainter::Antialiasing);
      QLinearGradient tBg(0, 0, 0, height());
      tBg.setColorAt(0, QColor("#101216"));
      tBg.setColorAt(.65, QColor("#1e2025"));
      tBg.setColorAt(1, QColor("#33353a"));

      tGrid.setClipRect(0, 0, aWidth, height());
      tGrid.fillRect(QRect(0, 0, aWidth, height()), tBg);
      QLinearGradient tFade(0, height() * .62, 0, height());
      tFade.setColorAt(0, QColor(240, 240, 250, 0));
      tFade.setColorAt(1, QColor(240, 240, 250, 72));
      tGrid.setPen(QPen(QBrush(tFade), 1));
      for (int tI = -18; tI <= 18; ++tI)
      {
         tGrid.drawLine(QPointF(aWidth * .5 + tI * aWidth * .018, height() * .62),
                        QPointF(aWidth * .5 + tI * aWidth * .115, height()));
      }
      for (int tI = 0; tI < 12; ++tI)
      {
         int tY = qRound(height() * (.62 + .012 * tI + .002 * tI * tI));
         tGrid.drawLine(0, tY, aWidth, tY);
      }
   }
}

//----------------------------------------------------------------------------
/** @brief Draw the pane border, axes and title. */
//----------------------------------------------------------------------------
void Comparison::drawFrame(QPainter &aPainter, int aPane, int aX, int aWidth)
{
   aPainter.drawImage(aX, 0, mBackdrop);
   aPainter.setPen(QPen(QColor("#55575d"), 1));
   aPainter.setBrush(Qt::NoBrush);
   aPainter.drawRoundedRect(QRect(aX + 1, 1, aWidth - 2, height() - 2), 6, 6);
   aPainter.setPen(QColor("#adafb6"));
   for (int tSide : {-1, 1})
   {
      for (int tEdge : {-1, 1})
      {
         const QPoint tCorner(aX + (tSide == 1 ? 13 : aWidth - 13), tEdge == 1 ? 13 : height() - 13);
         aPainter.drawLine(tCorner, tCorner + QPoint(tSide * 11, 0));
         aPainter.drawLine(tCorner, tCorner + QPoint(0, tEdge * 11));
      }
   }
   if (aWidth > 380 && height() > 250)
   {
      drawAxes(aPainter, QPoint(aX + aWidth - 51, 78));
   }
   QFont tTitle = font();
   tTitle.setPixelSize(20);
   tTitle.setBold(true);
   aPainter.setFont(tTitle);
   aPainter.setPen(Qt::white);
   const QString tLabel = aPane ? "Mapped" : "Original";
   aPainter.drawText(QRect(aX + 56, 2, aWidth - 60, 32), Qt::AlignVCenter | Qt::AlignLeft, tLabel);
   tTitle.setPixelSize(13);
   aPainter.setFont(tTitle);
   aPainter.save();
   aPainter.translate(aX + 34, 18);
   aPainter.setPen(QPen(Qt::white, 1.6));
   aPainter.setBrush(Qt::NoBrush);
   aPainter.drawPolygon(QPolygon() << QPoint(0, -12) << QPoint(11, -6) << QPoint(11, 6) << QPoint(0, 12)
                                   << QPoint(-11, 6) << QPoint(-11, -6));
   aPainter.drawPolyline(QPolygon() << QPoint(-11, -6) << QPoint(0, 0) << QPoint(11, -6));
   aPainter.drawLine(0, 0, 0, 12);
   aPainter.restore();
}

//----------------------------------------------------------------------------
/** @brief Label the active source or mapped selection. */
//----------------------------------------------------------------------------
void Comparison::drawSelection(QPainter &aPainter, int aPane, int aX, int aWidth)
{
   if (mSelected)
   {
      aPainter.setPen(QColor("#ff842b"));
      QString tTitle = mPrinter ? "Tool %1" : "Source %1";
      int tNumber = mSelected;
      if (aPane && !mPrinter)
      {
         tTitle = "Tool %1";
         tNumber = hasPart() ? partTarget() : mMap.value(mSelected);
         if (!tNumber)
         {
            tTitle = "Choose tool";
         }
         else if (!hasPart() && targetsFor(mSelected).size() > 1)
         {
            tTitle = "Multiple tools";
         }
      }
      aPainter.drawText(QRect(aX + 12, 2, aWidth - 45, 32), Qt::AlignRight | Qt::AlignVCenter,
                        tTitle.contains("%1") ? tTitle.arg(tNumber) : tTitle);
   }
}

void Comparison::paintEvent(QPaintEvent *)
{
   QPainter tP(this);
   tP.setRenderHint(QPainter::Antialiasing);
   tP.setRenderHint(QPainter::SmoothPixmapTransform);
   int tW = paneRect(0).width();
   int tH = paneRect(0).height();
   bool tUnknown = hasUnknown();
   if (tW < 5 || tH < 5)
   {
      return;
   }
   if (!mScene.mFaces.isEmpty())
   {
      const float tScale = mSettle.isActive() ? mMotionScale : 2.f;
      QSize tSize(qRound(tW * tScale), qRound(tH * tScale));
      if (mDirty || mLeft.size() != tSize)
      {
         render(tSize, tScale);
      }
      if (mColorsDirty)
      {
         recolor();
      }
   }
   prepareBackdrop(tW);
   tP.fillRect(rect(), QColor("#17191c"));
   tP.setPen(QColor("#858588"));
   tP.drawLine(tW + 4, 0, tW + 4, height());
   for (int tJ = 0; tJ < 2; ++tJ)
   {
      int tX = tJ * (tW + 8);
      drawFrame(tP, tJ, tX, tW);
      drawSelection(tP, tJ, tX, tW);
      tP.setFont(font());
      tP.setPen(QColor("#bdc9d6"));
      if (mScene.mFaces.isEmpty())
      {
         tP.drawText(QRect(tX + 10, 32, tW - 20, tH), Qt::AlignCenter | Qt::TextWordWrap,
                     mScene.mWarning.isEmpty()
                         ? (tJ ? "Your mapped preview will appear here" : "Drop a 3MF or OBJ here or choose Open")
                         : mScene.mWarning);
      }
      else
      {
         tP.drawImage(paneRect(tJ), tJ ? mRight : mLeft);
         if (tUnknown && (!tJ || mVisibleTools.contains(0)))
         {
            tP.drawText(QRect(tX, height() - 24, tW, 22), Qt::AlignCenter,
                        tJ ? "Inherited tool shown in gray" : "Unknown or inherited colors appear gray");
         }
      }
   }
   if (mFirstPaintPending)
   {
      tP.end();
      mFirstPaintPending = false;
      emit previewsPainted();
   }
}
void Comparison::mousePressEvent(QMouseEvent *aE)
{
   mPress = aE->pos();
   mLast = mPress;
   mClick = aE->button() == Qt::LeftButton && !(aE->modifiers() & Qt::ShiftModifier);
   setCursor(Qt::ClosedHandCursor);
}
void Comparison::mouseReleaseEvent(QMouseEvent *aE)
{
   if (mClick && aE->button() == Qt::LeftButton &&
       (aE->pos() - mPress).manhattanLength() < QApplication::startDragDistance())
   {
      pick(aE->pos());
   }
   mClick = false;
   setCursor(Qt::OpenHandCursor);
}
void Comparison::mouseDoubleClickEvent(QMouseEvent *)
{
   selectTool(0, false);
   resetView();
}
/** A stationary camera always gets the supersampled preview. */
void Comparison::settle()
{
   update();
}
void Comparison::mouseMoveEvent(QMouseEvent *aE)
{
   if (mClick && (aE->pos() - mPress).manhattanLength() < QApplication::startDragDistance())
   {
      return;
   }
   mClick = false;
   QPointF tDelta = QPointF(aE->pos()) - mLast;
   mLast = aE->pos();
   if (mPanMode || (aE->buttons() & Qt::RightButton) || (aE->modifiers() & Qt::ShiftModifier))
   {
      mPan += tDelta;
   }
   else
   {
      mYaw -= float(tDelta.x()) * .012f;
      mTilt = qBound(-1.570796f, mTilt + float(tDelta.y()) * .012f, 1.570796f);
   }
   mSettle.start(160);
   mDirty = true;
   update();
}
void Comparison::wheelEvent(QWheelEvent *aE)
{
   // Keep the inspected layer under the pointer in either synchronized pane.
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
   const QPointF tPointer = aE->position();
#else
   const QPointF tPointer = aE->posF();
#endif
   const QRect tPane = paneRect(paneRect(1).contains(tPointer.toPoint()) ? 1 : 0);
   const float tBefore = mZoom;
   zoomBy(aE->angleDelta().y() / 120.);
   if (tPane.contains(tPointer.toPoint()))
   {
      mPan += (tPointer - QRectF(tPane).center()) * (1. - mZoom / tBefore);
   }
   aE->accept();
}
void Comparison::zoomBy(double aSteps)
{
   float tOld = mZoom;
   mZoom = qBound(.2f, mZoom * float(std::pow(1.15, aSteps)), 160.f);
   mPan *= mZoom / tOld;
   mSettle.start(160);
   mDirty = true;
   update();
}
void Comparison::initializeProfiles(const PrinterProfiles &aProfiles)
{
   mProfiles = aProfiles;
}

const PrinterProfiles &Comparison::profiles() const
{
   return mProfiles;
}

const Palette &Comparison::sourceColors() const
{
   return mSource;
}

const QJsonArray &Comparison::mixes() const
{
   return mMixes;
}

void Comparison::initializeMixes(const QJsonArray &aMixes)
{
   mMixes = aMixes;
}

ColorMix::Mode Comparison::matchMode() const
{
   return mMatchMode;
}

const Palette &Comparison::printerColors() const
{
   return mRack;
}

void Comparison::setPanMode(bool aEnabled)
{
   mPanMode = aEnabled;
}

void Comparison::zoomIn()
{
   zoomBy(1.);
}

bool Comparison::usingGpu() const
{
   return mUsingGpu;
}

bool Comparison::hasPart() const
{
   return mSeed >= 0;
}

const Mapping &Comparison::mapping() const
{
   return mMap;
}

QUndoStack &Comparison::history()
{
   return mHistory;
}

int Comparison::partTarget() const
{
   return hasPart() ? destination(mSeed) : 0;
}

const PartEdits &Comparison::edits() const
{
   return mEdits;
}

int Comparison::selectedTool() const
{
   return mSelected;
}

bool Comparison::printerSelection() const
{
   return mPrinter;
}
} // namespace ColorMapper

// UNCLASSIFIED

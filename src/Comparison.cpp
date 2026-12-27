// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Comparison.cpp
 * @brief Display and pick matching surfaces in two preview panes.
 * @date 2026-12-25
 *
 * @details Follow paintEvent() to render() when the viewpoint changes. The platform renderer or CPU
 *    rasterizer writes a packed visibility buffer. recolor() uses each visible sample to produce both
 *    original and mapped colors. A palette edit can reuse the depth result. Picking reads the same
 *    face identifiers. A local selection becomes an edit when the command code in
 *    ComparisonHistory.cpp translates the selected faces to paint leaves.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
//------------------------------------------------------------------------------
/**
 * @brief Initialize Comparison for synchronized model previews.
 *
 * @details Both panes observe one selection model and use the same camera.
 *
 * @param aParent Owning Qt widget.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
Comparison::Comparison(QWidget *aParent) : QWidget(aParent)
{
   mSettle.setSingleShot(true);
   connect(&mSettle, &QTimer::timeout, this, &Comparison::settle);
   setMinimumHeight(175);
   setCursor(Qt::OpenHandCursor);
   setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

//------------------------------------------------------------------------------
/**
 * @brief Replace preview geometry and invalidate the previous visibility buffer.
 *
 * @details Invalidate GPU buffers, picking state and geometry-dependent caches before using the new
 *    mesh.
 *
 * @param aScene Triangulated geometry.
 * @param aEdits Per-leaf overrides.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::setScene(const Scene &aScene, const PartEdits &aEdits)
{
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
   mGpu.clearMesh();
#endif
   mUsingGpu = false;
   mPartIndex = PartIndex();
   mScene = aScene;
   mReference.clear();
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

//------------------------------------------------------------------------------
/**
 * @brief Resolve the current rack's optical correction factors.
 *
 * @details The result depends on the current optical preferences and the loaded materials.
 *
 * @param None.
 *
 * @return Slot multipliers, or an empty map when optical correction is disabled.
 */
//------------------------------------------------------------------------------
OpticalWeights Comparison::optics() const
{
   if (!mUseOptics)
   {
      return OpticalWeights();
   }
   return mOptics.weights(mRack, mProfiles.mPrinters.isEmpty() ? QJsonObject()
                                                               : mProfiles.mPrinters.at(mProfiles.mActive).mFilaments);
}

//------------------------------------------------------------------------------
/**
 * @brief Select the project's optical inputs and enable or bypass their contribution.
 *
 * @details Keep the input measurements available when preview corrections are switched off.
 *
 * @param aInput Optical hints from the current project.
 * @param aEnabled True to enable optical correction.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::setOptics(const FilamentOptics &aInput, bool aEnabled)
{
   mUseOptics = aEnabled;
   mOptics = aInput;
   mScoreDirty = true;
   mColorsDirty = true;
   update();
}

//------------------------------------------------------------------------------
/**
 * @brief Change only the mapped preview, leaving assignments and export untouched.
 *
 * @details Changing the displayed layer height must leave the stored printer recipe untouched.
 *
 * @param aMode Blended, physical layers or realistic.
 * @param aHeight Preview layer height in millimeters.
 * @param aAxis Build direction, 0 for X, 1 for Y or 2 for Z.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::setLayerPreview(LayerPreview::Mode aMode, double aHeight, int aAxis)
{
   mAutomatic = aAxis == BestAppearance;
   mScoreDirty = true;
   mLayers.configure(aMode, aHeight, mAutomatic ? mPreferredAxis : aAxis);
   mColorsDirty = true;
   update();
}

//------------------------------------------------------------------------------
/**
 * @brief Calculate visual weights at the independent preview height.
 *
 * @details Use the display thickness when computing visibility for the layer simulation.
 *
 * @param None.
 *
 * @return Estimated spool visibility for the mapped panel only.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Install both palettes and the whole-tool assignments.
 *
 * @details The palettes and the mapping form one consistent view of the current project.
 *
 * @param aSource Editable source colors.
 * @param aRack Physical slot colors.
 * @param aMap Source-to-destination assignments.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap)
{
   mSource = aSource;
   mRack = aRack;
   mMap = aMap;
   mScoreDirty = true;
   mColorsDirty = true;
   update();
}

//------------------------------------------------------------------------------
/**
 * @brief Return the camera to its initial orientation and scale.
 *
 * @details Discard user pan and zoom so the whole model can be framed again.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Orthographic projection used during software rasterization.
 *
 * @details The panes share visibility and camera state. Resolve physical colors, virtual colors and
 *    local edits after identifying the visible face.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Camera
{
   Point mRight, mUp, mEye, mCenter;
   float mScale, mX, mY;

   //------------------------------------------------------------------------------
   /**
    * @brief Compute screen height first so workers can reject off-band faces.
    *
    * @details Row bounds are useful even when a worker does not need the other projected coordinates.
    *
    * @param aPoint Model-space vertex.
    *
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
    * @details Project relative to the model center to keep both panes aligned.
    *
    * @param aPoint Model-space vertex.
    * @param aY Previously computed projected Y in pixels.
    *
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
 * @details Limit raster accesses to the allocated image.
 *
 * @param aValue Projected coordinate.
 * @param aMax Image extent in pixels.
 *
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
 * @brief Avoid thread startup and repeated vertex reads on fine, low-overdraw meshes.
 *
 * @details Sample projected bounding boxes to estimate work per frame. A triangle crossing many row
 *    bands costs more to revisit than one confined to a few rows.
 *
 * @param aCamera Projection and lighting data for this frame.
 * @param aFaces Triangles in scene order.
 * @param aWidth Render width in pixels.
 * @param aHeight Render height in pixels.
 *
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
 * @details The lower and upper segments meet at the middle projected vertex.
 *
 * @param aLow First vertex, returned with the lowest Y.
 * @param aMid Second vertex, returned with the middle Y.
 * @param aHigh Third vertex, returned with the highest Y.
 *
 * @return None.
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
 * @details Use the two edges crossing this row to find the span inside the viewport.
 *
 * @param aY Pixel row in the render target.
 * @param aLow Vertex with the smallest projected Y coordinate.
 * @param aMid Vertex between the two Y extremes.
 * @param aHigh Vertex with the largest projected Y coordinate.
 * @param aW Render width in pixels.
 * @param aFirst Left pixel bound, tightened in place.
 * @param aLast Exclusive right bound, tightened in place.
 *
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
 * @brief Read immutable geometry only.
 *
 * @details No worker accesses a Qt widget. Only the worker responsible for a row writes its depth and
 *    face samples. This avoids synchronization between neighboring bands.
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
 *
 * @return None.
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

//------------------------------------------------------------------------------
/**
 * @brief Offscreen CPU render for missing slicer previews.
 *
 * @details Fit the actual projected vertices to keep tall and wide plates legible. No widget or GPU
 *    context. Use a separate offscreen view so browsing plates cannot disturb the main camera.
 *
 * @param aScene Triangulated geometry.
 * @param aColors Palette indexed by tool ID.
 *
 * @return Plate image, or a null image if there is no visible geometry.
 */
//------------------------------------------------------------------------------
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
   // Find the projected bounds before fitting the object to a thumbnail.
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
   // Convert visible samples to swatches only after depth ordering is settled.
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

//------------------------------------------------------------------------------
/**
 * @brief Rasterize once.
 *
 * @details Store the visible source ID and light level per pixel so palette and dropdown changes never
 *    need to traverse the mesh. The visibility pass can be reused for palette edits because it stores
 *    face IDs and shade rather than final RGB.
 *
 * @param aSize Render target size in pixels.
 * @param aScale Projection scale.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Pass the same projection to the layer sampler and the visibility renderer.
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
   // Allocate both output images at the resolution of the shared visibility pass.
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

//------------------------------------------------------------------------------
/**
 * @brief Selection is independent of color.
 *
 * @details A printer selection groups all its sources. The selected number belongs to the pane that
 *    supplied the pick.
 *
 * @param aNumber One-based tool number.
 * @param aPrinter True for the printer side.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Limit the next selection to a connected part.
 *
 * @details Changing the edit scope invalidates a part selection that no longer applies.
 *
 * @param aEnabled Whether to enable this mode.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::setPartMode(bool aEnabled)
{
   mPartMode = aEnabled;
   selectTool(0, false);
}

//------------------------------------------------------------------------------
/**
 * @brief Resolve a face through its local edit first and its source mapping second.
 *
 * @details A local leaf override takes precedence over the source tool's default destination.
 *
 * @param aFace Zero-based index into the current scene's faces.
 *
 * @return Effective tool for the face after applying local overrides.
 */
//------------------------------------------------------------------------------
int Comparison::destination(int aFace) const
{
   const Face &tF = mScene.mFaces.at(aFace);
   return mEdits.value(tF.mLeaf, mMap.value(tF.mTool));
}

//------------------------------------------------------------------------------
/**
 * @brief Recompute the destination palette after rack or recipe edits.
 *
 * @details A single source may contribute to several output tools after local edits.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::refreshTargets()
{
   mScoreDirty = true;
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

//------------------------------------------------------------------------------
/**
 * @brief Collect the destinations linked to a source for highlighting.
 *
 * @details Collect all affected destinations so the mapped pane highlights the correct pieces.
 *
 * @param aSource Source tool ID.
 *
 * @return Destinations used by the source, including local overrides.
 */
//------------------------------------------------------------------------------
QSet<int> Comparison::targetsFor(int aSource) const
{
   QSet<int> tResult = mLocalTargets.value(aSource);
   tResult.insert(mMap.value(aSource));
   return tResult;
}

//------------------------------------------------------------------------------
/**
 * @brief Precompute normal and dimmed shades for both preview palettes.
 *
 * @details Build separate lookup tables for each pane and emphasis state outside the pixel loop.
 *
 * @param aLut Output tables indexed by pane and dimming state, then by color and shade.
 * @param aTargets Physical and virtual destination colors.
 * @param aPalette Compact source palette with entry zero reserved for unknown colors.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Test the selection outline separately from deposited layer colors.
 *
 * @details A neighboring selection change identifies an outline even when adjacent faces share a
 *    color.
 *
 * @param aIndex Linear pixel position.
 * @param aWidth Render width.
 *
 * @return True if a selected sample touches the edge of the selection.
 */
//------------------------------------------------------------------------------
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

namespace
{
constexpr int ReferenceSize = 180;
}

//------------------------------------------------------------------------------
/**
 * @brief Cache one small front view of the current plate.
 * @details Only the mesh changes visibility here. Use a slight tilt so that
 *    flat parts are visible too. Never use the interactive camera or its zoom.
 * @param None.
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::buildReference()
{
   const float tHalf = ReferenceSize * .5f;
   const float tScale = .96f * tHalf / mRadius;
   const Point tRight(1, 0, 0);
   const Point tEye = Point(0, -1, .16f).normalized();
   const Point tUp = Point::crossProduct(tEye, tRight);
   const Camera tCamera{tRight, tUp, tEye, mCenter, tScale, tHalf, tHalf};
   mReferenceCamera = {tRight, tUp, tEye, mCenter, mExtent, tScale, tHalf, tHalf, 1};
   mReference.fill(0, ReferenceSize * ReferenceSize);
   QVector<float> tDepth(mReference.size(), -std::numeric_limits<float>::infinity());
   rasterRows(mScene.mFaces, tCamera, tEye, ReferenceSize, ReferenceSize, 0, ReferenceSize,
              tDepth.data(), mReference.data());
}

//------------------------------------------------------------------------------
/**
 * @brief Estimate the visible error for one candidate stack direction.
 * @details Compare deposited colors with the intended mapped blend. Penalize
 *    changes in that error between adjacent pixels so intended label edges
 *    are preserved while extra stripes and lost detail count against the axis.
 * @param aAxis Candidate coordinate index.
 * @param aWeights Optical weights for the current display thickness.
 * @param aTable Undimmed shade table shared with the mapped view.
 * @return Summed squared RGB error plus horizontal and vertical differences.
 */
//------------------------------------------------------------------------------
double Comparison::axisError(int aAxis, const OpticalWeights &aWeights, const QVector<QRgb> &aTable) const
{
   LayerPreview tPreview;
   tPreview.configure(mLayers.mode(), mLayers.height(), aAxis);
   tPreview.prepare(mReferenceCamera, mRack.size(), mMixes, aWeights);
   QVector<Point> tErrors(mReference.size());
   double tScore = 0;
   for (int tI = 0; tI < mReference.size(); ++tI)
   {
      const int tId = mReference.at(tI) >> 8;
      if (!tId)
      {
         continue;
      }
      const int tTarget = destination(tId - 1);
      // Solid spools have no blend error. Their surface ridges should not bias the axis.
      if (tTarget <= mRack.size() || tTarget >= aTable.size() / 256)
      {
         continue;
      }
      const int tX = tI % ReferenceSize;
      const int tShade = mReference.at(tI) & 255;
      const QRgb tGoal = aTable.at(tTarget * 256 + tShade);
      const QRgb tActual = tPreview.sample(mScene.mFaces.at(tId - 1), tId, tX, tI / ReferenceSize,
                                          tTarget, tShade, aTable.constData());
      const Point tError(qRed(tActual) - qRed(tGoal), qGreen(tActual) - qGreen(tGoal),
                         qBlue(tActual) - qBlue(tGoal));
      tErrors[tI] = tError;
      tScore += tError.lengthSquared();
      if (tX && mReference.at(tI - 1))
      {
         tScore += (tError - tErrors.at(tI - 1)).lengthSquared();
      }
      if (tI >= ReferenceSize && mReference.at(tI - ReferenceSize))
      {
         tScore += (tError - tErrors.at(tI - ReferenceSize)).lengthSquared();
      }
   }
   return tScore;
}

//------------------------------------------------------------------------------
/**
 * @brief Choose the least distorted preview without rotating the mesh.
 * @details Prefer printer Z on ties and skip scoring for a solid rack.
 * @param aWeights Current optical correction factors.
 * @param aTable Mapped colors at each brightness.
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::chooseAxis(const OpticalWeights &aWeights, const QVector<QRgb> &aTable)
{
   mPreferredAxis = 2;
   if (!mMixes.isEmpty() && !mScene.mFaces.isEmpty())
   {
      if (mReference.isEmpty())
      {
         buildReference();
      }
      double tBest = std::numeric_limits<double>::infinity();
      for (int tAxis : {2, 1, 0})
      {
         const double tError = axisError(tAxis, aWeights, aTable);
         if (tError < tBest)
         {
            tBest = tError;
            mPreferredAxis = tAxis;
         }
      }
   }
   mScoreDirty = false;
   mLayers.configure(mLayers.mode(), mLayers.height(), mPreferredAxis);
   emit appearanceAxisChanged(mPreferredAxis);
}

//------------------------------------------------------------------------------
/**
 * @brief Apply palette and selection changes to visible faces.
 *
 * @details Use the common visibility buffer for both images. Only the mapped side needs the layer
 *    sampler.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Evaluate optical weights for the active preview thickness.
   const OpticalWeights tWeights = previewWeights();
   const Palette tTargets = ColorMix::destinations(mRack, mMixes, tWeights);
   const bool tLayers = mLayers.enabled();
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
   // Build the shade tables outside the per-pixel loop.
   QVector<QRgb> tLut[2][2];
   buildShades(tLut, tTargets, tPalette);
   if (tLayers)
   {
      if (mAutomatic && mScoreDirty)
      {
         chooseAxis(tWeights, tLut[1][0]);
      }
      mLayers.prepare(mLayerCamera, mRack.size(), mMixes, tWeights);
   }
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

//------------------------------------------------------------------------------
/**
 * @brief Check whether an inherited or unresolved tool needs a preview notice.
 *
 * @details Unresolved tools must remain distinguishable from a deliberately chosen dark swatch.
 *
 * @param None.
 *
 * @return True if the preview contains unresolved colors.
 */
//------------------------------------------------------------------------------
bool Comparison::hasUnknown() const
{
   bool tUnknown = mVisibleTools.contains(0);
   for (int tI : mVisibleTools)
   {
      tUnknown |= !mSource.value(tI).isValid();
   }
   return tUnknown;
}

//------------------------------------------------------------------------------
/**
 * @brief Locate a model viewport within the comparison widget.
 *
 * @details The two rectangles account for the gap between the views.
 *
 * @param aPane Preview pane index.
 *
 * @return Bounds of the requested preview in widget coordinates.
 */
//------------------------------------------------------------------------------
QRect Comparison::paneRect(int aPane) const
{
   int tW = (width() - 8) / 2;
   return QRect(aPane * (tW + 8), 34, tW, height() - 36 - (hasUnknown() ? 22 : 4));
}

/** Read the frontmost tool, using exactly the same projection as painting. */

//------------------------------------------------------------------------------
/**
 * @brief Read the last settled frame.
 *
 * @details Hovering must never trigger a render. The background identifier is reserved. Convert the
 *    packed visible identifier back to a zero-based face index.
 *
 * @param aPosition Position in widget coordinates.
 * @param aRight True to sample the mapped pane, false for the original pane.
 *
 * @return Zero-based face index, or -1 for background or a frame awaiting a full-resolution render.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Select the frontmost surface at the click location.
 *
 * @details The pane establishes which palette owns the selected tool. Keep the original face as the
 *    anchor for a local edit.
 *
 * @param aPosition Position in widget coordinates.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Project the world axes with the same orientation as the preview camera.
 *
 * @details The orientation indicator follows the same rotation as the shared model.
 *
 * @param aP Painter for the preview.
 * @param aCenter Projection center.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Cache the common floor grid until the preview size changes.
 *
 * @details The floor grid depends on the viewport dimensions rather than the current palette.
 *
 * @param aWidth Width of one pane in logical pixels.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Draw the pane border, axes and title.
 *
 * @details The pane title and border provide context even when no geometry is visible.
 *
 * @param aPainter Active painter for the comparison widget.
 * @param aPane Zero for the original pane or one for the mapped pane.
 * @param aX Left edge of the pane in logical pixels.
 * @param aWidth Width of one pane in logical pixels.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Leave space for the model when the viewport is narrow.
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

//------------------------------------------------------------------------------
/**
 * @brief Label the active source or mapped selection.
 *
 * @details A selection can refer to multiple mapped tools when individual parts have overrides.
 *
 * @param aPainter Active painter for the comparison widget.
 * @param aPane Zero for the original pane or one for the mapped pane.
 * @param aX Left edge of the pane in logical pixels.
 * @param aWidth Width of one pane in logical pixels.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Draw the visible area requested by Qt.
 *
 * @details Update geometry and color caches before composing the panes and selection overlays.
 *
 * @param 1 Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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
   // Resolve any stale geometry before drawing the two color interpretations.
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
   // Reuse the backdrop while compositing the independently colored panes.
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
   // Notify the loading workflow only after the first frame has been drawn.
   if (mFirstPaintPending)
   {
      tP.end();
      mFirstPaintPending = false;
      emit previewsPainted();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Remember the start of a pick or camera drag.
 *
 * @details Remember the press location so a short click can be distinguished from a drag.
 *
 * @param aE Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::mousePressEvent(QMouseEvent *aE)
{
   mPress = aE->pos();
   mLast = mPress;
   mClick = aE->button() == Qt::LeftButton && !(aE->modifiers() & Qt::ShiftModifier);
   setCursor(Qt::ClosedHandCursor);
}

//------------------------------------------------------------------------------
/**
 * @brief Complete a click selection or finish the drag.
 *
 * @details Only a completed click should initiate a pick after camera interaction.
 *
 * @param aE Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Clear highlighting and restore the camera.
 *
 * @details A double click provides a way back to the fitted view.
 *
 * @param 1 Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::mouseDoubleClickEvent(QMouseEvent *)
{
   selectTool(0, false);
   resetView();
}

//------------------------------------------------------------------------------
/**
 * @brief A stationary camera always gets the supersampled preview.
 *
 * @details After interaction stops, regenerate the settled image used for precise picking.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::settle()
{
   update();
}

//------------------------------------------------------------------------------
/**
 * @brief Pan or orbit both views once the drag threshold is exceeded.
 *
 * @details Apply camera movement to both panes so the user can compare the same surface.
 *
 * @param aE Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Handle wheel input without changing tool assignments.
 *
 * @details Use the wheel delta to adjust the shared magnification.
 *
 * @param aE Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Scale both views while preserving the pan offset.
 *
 * @details Keep zoom within the supported camera range and schedule a redraw.
 *
 * @param aSteps Number of wheel increments.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::zoomBy(double aSteps)
{
   float tOld = mZoom;
   mZoom = qBound(.2f, mZoom * float(std::pow(1.15, aSteps)), 160.f);
   mPan *= mZoom / tOld;
   mSettle.start(160);
   mDirty = true;
   update();
}

//------------------------------------------------------------------------------
/**
 * @brief Seed the printer selection before recording undo commands.
 *
 * @details Install the saved profiles before edits begin so history belongs to the active rack.
 *
 * @param aProfiles Saved printers and active index.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::initializeProfiles(const PrinterProfiles &aProfiles)
{
   mProfiles = aProfiles;
   mScoreDirty = true;
}

//------------------------------------------------------------------------------
/**
 * @brief Inspect the printer collection and its active index.
 *
 * @details Callers stage profile edits on a copy before committing through the undo stack.
 *
 * @param None.
 *
 * @return Printer profiles and active selection.
 */
//------------------------------------------------------------------------------
const PrinterProfiles &Comparison::profiles() const
{
   return mProfiles;
}

//------------------------------------------------------------------------------
/**
 * @brief Read the working palette, which may differ from the author's colors.
 *
 * @details These are the working swatches. The file palette is preserved separately for restoration.
 *
 * @param None.
 *
 * @return Editable colors keyed by source ID.
 */
//------------------------------------------------------------------------------
const Palette &Comparison::sourceColors() const
{
   return mSource;
}

//------------------------------------------------------------------------------
/**
 * @brief Inspect recipes in the order used by the destination controls.
 *
 * @details The array order determines destination numbers above the physical rack.
 *
 * @param None.
 *
 * @return Current virtual tool recipes in destination order.
 */
//------------------------------------------------------------------------------
const QJsonArray &Comparison::mixes() const
{
   return mMixes;
}

//------------------------------------------------------------------------------
/**
 * @brief Install the initial recipes without recording an edit.
 *
 * @details Opening a document supplies the initial recipe list outside user edit history.
 *
 * @param aMixes Ordered virtual tool recipes.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::initializeMixes(const QJsonArray &aMixes)
{
   mMixes = aMixes;
   mScoreDirty = true;
}

//------------------------------------------------------------------------------
/**
 * @brief Read the current policy for creating virtual destinations.
 *
 * @details The selected policy controls when matching may add a recipe.
 *
 * @param None.
 *
 * @return Policy used to generate virtual destinations.
 */
//------------------------------------------------------------------------------
ColorMix::Mode Comparison::matchMode() const
{
   return mMatchMode;
}

//------------------------------------------------------------------------------
/**
 * @brief Read the physical rack without appending virtual colors.
 *
 * @details The active rack excludes virtual destinations and hidden slots.
 *
 * @param None.
 *
 * @return Loaded printer colors.
 */
//------------------------------------------------------------------------------
const Palette &Comparison::printerColors() const
{
   return mRack;
}

//------------------------------------------------------------------------------
/**
 * @brief Choose whether a left drag pans or orbits the camera.
 *
 * @details The drag gesture changes meaning while both panes retain the same viewpoint.
 *
 * @param aEnabled Whether to enable this mode.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::setPanMode(bool aEnabled)
{
   mPanMode = aEnabled;
}

//------------------------------------------------------------------------------
/**
 * @brief Increase magnification in both panes.
 *
 * @details Use the same zoom path as wheel input.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Comparison::zoomIn()
{
   zoomBy(1.);
}

//------------------------------------------------------------------------------
/**
 * @brief Identify which renderer produced the current picking buffer.
 *
 * @details The selected backend can fall back when device setup or readback fails.
 *
 * @param None.
 *
 * @return True if the current visibility buffer was rendered on the GPU.
 */
//------------------------------------------------------------------------------
bool Comparison::usingGpu() const
{
   return mUsingGpu;
}

//------------------------------------------------------------------------------
/**
 * @brief Check whether a picked face anchors a local selection.
 *
 * @details The seed face anchors a local edit to a connected component.
 *
 * @param None.
 *
 * @return True if a connected part is selected.
 */
//------------------------------------------------------------------------------
bool Comparison::hasPart() const
{
   return mSeed >= 0;
}

//------------------------------------------------------------------------------
/**
 * @brief Inspect whole-tool assignments before per-leaf overrides.
 *
 * @details Part overrides remain separate from these whole-source defaults.
 *
 * @param None.
 *
 * @return Current destination for each source tool.
 */
//------------------------------------------------------------------------------
const Mapping &Comparison::mapping() const
{
   return mMap;
}

//------------------------------------------------------------------------------
/**
 * @brief Access the common undo stack used by both previews.
 *
 * @details Color, profile and mapping changes share one chronological command stack.
 *
 * @param None.
 *
 * @return Undo stack shared by palette, profile and assignment edits.
 */
//------------------------------------------------------------------------------
QUndoStack &Comparison::history()
{
   return mHistory;
}

//------------------------------------------------------------------------------
/**
 * @brief Resolve the assignment at the selected seed face.
 *
 * @details The effective tool includes any override on the selected leaf.
 *
 * @param None.
 *
 * @return Effective destination of the seed face, or zero without a selection.
 */
//------------------------------------------------------------------------------
int Comparison::partTarget() const
{
   return hasPart() ? destination(mSeed) : 0;
}

//------------------------------------------------------------------------------
/**
 * @brief Inspect the overrides that will be applied during archive traversal.
 *
 * @details The keys are persistent paint leaf IDs rather than viewport coordinates.
 *
 * @param None.
 *
 * @return Paint leaf overrides keyed by leaf ID.
 */
//------------------------------------------------------------------------------
const PartEdits &Comparison::edits() const
{
   return mEdits;
}

//------------------------------------------------------------------------------
/**
 * @brief Read the selection in the tool numbering of the active pane.
 *
 * @details The selection number must be interpreted together with the selection side.
 *
 * @param None.
 *
 * @return Highlighted tool number.
 */
//------------------------------------------------------------------------------
int Comparison::selectedTool() const
{
   return mSelected;
}

//------------------------------------------------------------------------------
/**
 * @brief Identify which palette owns the current selection.
 *
 * @details The printer side uses destination IDs which may include virtual tools.
 *
 * @param None.
 *
 * @return True if the selection refers to the destination rack.
 */
//------------------------------------------------------------------------------
bool Comparison::printerSelection() const
{
   return mPrinter;
}
} // namespace ColorMapper

// UNCLASSIFIED

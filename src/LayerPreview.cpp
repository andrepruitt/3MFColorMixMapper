// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file LayerPreview.cpp
 * @brief Resolve visible filament layers on the mapped surface.
 * @date 2026-12-25
 *
 * @details The GPU or CPU has already chosen the frontmost triangle. Its plane gives height at the
 *    sample center without a second depth readback or mesh split. Only a color changes here. Picking
 *    always retains the original face ID.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "LayerPreview.hpp"
#include "ColorMix.hpp"
#include <cmath>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Interpolate two shaded colors using an eight-bit share of the second.
 *
 * @details The two weights add to 255. Integer rounding takes place only after combining the channel
 *    values.
 *
 * @param aFirst Underlying predicted shade.
 * @param aSecond Deposited filament shade.
 * @param aShare Contribution of the deposited shade.
 *
 * @return Weighted output color.
 */
//------------------------------------------------------------------------------
QRgb interpolate(QRgb aFirst, QRgb aSecond, int aShare)
{
   const int tRest = 255 - aShare;
   return qRgb((qRed(aFirst) * tRest + qRed(aSecond) * aShare + 127) / 255,
               (qGreen(aFirst) * tRest + qGreen(aSecond) * aShare + 127) / 255,
               (qBlue(aFirst) * tRest + qBlue(aSecond) * aShare + 127) / 255);
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Set preview-only parameters without changing the project or recipes.
 *
 * @details Clamp the preview settings at the boundary so all sampling paths receive a positive
 *    thickness.
 *
 * @param aMode Selected display mode.
 * @param aHeight Thickness of each layer in millimeters.
 * @param aAxis Build direction as a coordinate index.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void LayerPreview::configure(Mode aMode, double aHeight, int aAxis)
{
   mMode = aMode;
   mHeight = qBound(.01, aHeight, DefaultHeight);
   mAxis = qBound(0, aAxis, 2);
}

//------------------------------------------------------------------------------
/**
 * @brief Return whether the mapped image needs surface sampling.
 *
 * @details The blended path can reuse the ordinary palette lookup without computing a surface
 *    intersection.
 *
 * @param None.
 *
 * @return True for either layer mode.
 */
//------------------------------------------------------------------------------
bool LayerPreview::enabled() const
{
   return mMode != Blended;
}

//------------------------------------------------------------------------------
/**
 * @brief Return the layer thickness in millimeters.
 *
 * @details The returned value includes any clamping applied by configure().
 *
 * @param None.
 *
 * @return Preview thickness in millimeters.
 */
//------------------------------------------------------------------------------
double LayerPreview::height() const
{
   return mHeight;
}

//------------------------------------------------------------------------------
/**
 * @brief Return the active appearance model.
 *
 * @details The selected mode applies only to the mapped pane.
 *
 * @param None.
 *
 * @return Current display mode.
 */
//------------------------------------------------------------------------------
LayerPreview::Mode LayerPreview::mode() const
{
   return mMode;
}

//------------------------------------------------------------------------------
/**
 * @brief Distribute the desired spool shares by accumulating each component's deficit.
 *
 * @details Accumulate the share owed to each spool and spend one unit on the largest debt. A balanced
 *    cycle can repeat exactly.
 *
 * @param aParts Physical components with relative weights.
 *
 * @return Repeating sequence of physical spool IDs.
 */
//------------------------------------------------------------------------------
QVector<LayerPreview::Band> LayerPreview::fixedBands(const QJsonArray &aParts)
{
   QVector<double> tShares, tDebt;
   QVector<quint8> tIds;
   double tTotal = 0;
   for (const QJsonValue &tPart : aParts)
   {
      const QJsonObject tComponent = tPart.toObject();
      const double tRatio = tComponent.value("ratio").toDouble();
      tShares.append(tRatio);
      tTotal += tRatio;
      tIds.append(quint8(tComponent.value("extruder").toInt()));
      tDebt.append(0);
   }
   // Track fractional shares between layers instead of rounding every layer independently.
   QVector<Band> tBands;
   // Stop at the first complete cycle for exact ratios such as 2:1.
   // Bound memory even for arbitrary fractional recipes.
   for (int tLayer = 0; tLayer < 4096; ++tLayer)
   {
      int tBest = 0;
      for (int tI = 0; tI < tShares.size(); ++tI)
      {
         tDebt[tI] += tShares[tI] / tTotal;
         if (tDebt[tI] > tDebt[tBest])
         {
            tBest = tI;
         }
      }
      tDebt[tBest] -= 1;
      tBands.append(Band{tIds[tBest], 0, 0, 0});
      double tError = 0;
      for (double tDebtValue : tDebt)
      {
         tError += std::abs(tDebtValue);
      }
      if (tError < 1e-9)
      {
         break;
      }
   }
   return tBands;
}

//------------------------------------------------------------------------------
/**
 * @brief Dither between adjacent color stops in the requested height interval.
 *
 * @details Move through ordered color stops and carry fractional contributions forward between layers.
 *
 * @param aMix Gradient and optional height bounds.
 *
 * @return Height-indexed spool choices and neighboring stops.
 */
//------------------------------------------------------------------------------
QVector<LayerPreview::Band> LayerPreview::gradientBands(const QJsonObject &aMix) const
{
   const QJsonArray tStops = aMix.value("components").toArray();
   const double tStart = aMix.value("minz").toDouble(0);
   const double tEnd = aMix.value("maxz").toDouble(mSpan);
   const int tSize = int(qBound(1., mLayers, 16384.));
   QVector<Band> tBands;
   tBands.reserve(tSize);
   int tIndex = 1;
   double tDebt = .5;
   for (int tI = 0; tI < tSize; ++tI)
   {
      const double tZ = (tI + .5) * mLayers * mHeight / tSize;
      const double tAt = tEnd > tStart ? qBound(0., (tZ - tStart) / (tEnd - tStart), 1.) : 0;
      while (tIndex + 1 < tStops.size() && tAt > tStops.at(tIndex).toObject().value("position").toDouble())
      {
         ++tIndex;
      }
      const QJsonObject tA = tStops.at(tIndex - 1).toObject(), tB = tStops.at(tIndex).toObject();
      const double tLow = tA.value("position").toDouble(), tHigh = tB.value("position").toDouble();
      const double tFraction = qBound(0., (tAt - tLow) / (tHigh - tLow), 1.);
      const quint8 tFirst = quint8(tA.value("extruder").toInt()), tSecond = quint8(tB.value("extruder").toInt());
      tDebt += tFraction;
      const bool tUseSecond = tDebt >= 1;
      if (tUseSecond)
      {
         tDebt -= 1;
      }
      tBands.append(Band{tUseSecond ? tSecond : tFirst, tFirst, tSecond, quint8(qRound(255 * tFraction))});
   }
   return tBands;
}

//------------------------------------------------------------------------------
/**
 * @brief Cache the physical spool schedule and reset the projected face cache.
 *
 * @details A changed camera invalidates projected planes. Rebuild the recipe tables against the
 *    current physical rack.
 *
 * @param aCamera Orthographic projection for this frame.
 * @param aCount Physical spool count.
 * @param aMixes Current virtual recipes in destination order.
 * @param aWeights Estimated visibility by physical spool.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void LayerPreview::prepare(const LayerCamera &aCamera, int aCount, const QJsonArray &aMixes,
                           const OpticalWeights &aWeights)
{
   mCamera = aCamera;
   for (Plane &tPlane : mPlanes)
   {
      tPlane.mId = 0;
   }
   const double tSpan = 2. * mCamera.mExtent[mAxis];
   const double tLayers = qMax(1., std::ceil(tSpan / mHeight - 1e-6));
   mContrast.resize(aCount + 1);
   for (int tId = 1; tId <= aCount; ++tId)
   {
      // Reuse profile opacity and transmission weights. Thin, translucent
      // roads allow more of the predicted blend to show through.
      const double tSignal = aWeights.value(tId, 1.) - 1;
      mContrast[tId] = float(qBound(.12, .65 + 1.8 * tSignal + .18 * (mHeight - .15) / (mHeight + .15), 1.));
   }
   if (mRecipes == aMixes && mCount == aCount && mSpan == tSpan && mLayers == tLayers && mCachedHeight == mHeight)
   {
      return;
   }
   mCount = aCount;
   mSpan = tSpan;
   mLayers = tLayers;
   mCachedHeight = mHeight;
   mRecipes = aMixes;
   mBands.clear();
   if (!ColorMix::valid(aMixes, aCount))
   {
      return;
   }
   for (const QJsonValue &tValue : aMixes)
   {
      const QJsonObject tMix = tValue.toObject();
      mBands.append(ColorMix::gradient(tMix) ? gradientBands(tMix) : fixedBands(tMix.value("components").toArray()));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Intersect orthographic rays with a triangle plane once per visible face.
 *
 * @details The height at a pixel is affine over one triangle. Cache the base and two slopes instead of
 *    repeating the ray intersection.
 *
 * @param aPlane Cached height coefficients for the current face.
 * @param aFace Visible world-space triangle.
 * @param aId One-based face ID in the picking buffer.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void LayerPreview::project(Plane &aPlane, const Face &aFace, int aId) const
{
   const QVector3D tN = QVector3D::crossProduct(aFace.mB - aFace.mA, aFace.mC - aFace.mA);
   const double tDot = QVector3D::dotProduct(tN, mCamera.mEye);
   const QVector3D tV = aFace.mA - mCamera.mCenter;
   aPlane = Plane();
   aPlane.mId = aId;
   aPlane.mBase = (double(tV[mAxis]) + mCamera.mExtent[mAxis]) / mHeight;
   if (std::abs(tDot) < 1e-25)
   {
      return;
   }
   // Move in the image plane, then along the eye ray back to the face.
   // The resulting height function is affine even on sloping walls.
   const double tSlope = mCamera.mEye[mAxis] / tDot;
   const double tScale = mCamera.mScale * mHeight;
   aPlane.mDx = (mCamera.mRight[mAxis] - tSlope * QVector3D::dotProduct(tN, mCamera.mRight)) / tScale;
   aPlane.mDy = (tSlope * QVector3D::dotProduct(tN, mCamera.mUp) - mCamera.mUp[mAxis]) / tScale;
   const double tX = mCamera.mX + QVector3D::dotProduct(tV, mCamera.mRight) * mCamera.mScale;
   const double tY = mCamera.mY - QVector3D::dotProduct(tV, mCamera.mUp) * mCamera.mScale;
   aPlane.mBase += (.5 - tX) * aPlane.mDx + (.5 - tY) * aPlane.mDy;
   aPlane.mWall = 1.f - qMin(1.f, std::abs(tN[mAxis]) / tN.length());
   if (tN[(mAxis + 1) % 3] == 0 && tN[(mAxis + 2) % 3] == 0)
   {
      // A horizontal cap belongs to the last deposited layer beneath it.
      aPlane.mDx = aPlane.mDy = 0;
      aPlane.mBase = (double(tV[mAxis]) + mCamera.mExtent[mAxis]) / mHeight - 1e-5;
   }
   const double tFootprint = std::hypot(aPlane.mDx, aPlane.mDy) * qMax(1.f, mCamera.mSamples);
   const double tPixels = 1. / qMax(1e-9, tFootprint);
   aPlane.mDetail = float(qBound(0., (tPixels - .35) / 1.45, 1.));
}

//------------------------------------------------------------------------------
/**
 * @brief Shade a mapped pixel using its model-space build height.
 *
 * @details Resolve the physical spool first. At low magnification the predicted swatch suppresses
 *    aliasing between thin layers.
 *
 * @param aFace Visible world-space triangle.
 * @param aId One-based face ID in the picking buffer.
 * @param aX Horizontal sample coordinate.
 * @param aY Vertical sample coordinate.
 * @param aTarget Mapped tool after part overrides.
 * @param aShade Lighting byte from the visibility pass.
 * @param aLut Shaded destination palette for the current selection state.
 *
 * @return Final opaque color of the mapped sample.
 */
//------------------------------------------------------------------------------
QRgb LayerPreview::sample(const Face &aFace, int aId, int aX, int aY, int aTarget, int aShade, const QRgb *aLut)
{
   Plane &tPlane = mPlanes[aId & 255];
   if (tPlane.mId != aId)
   {
      project(tPlane, aFace, aId);
   }
   const double tPosition = qBound(0., tPlane.mBase + tPlane.mDx * aX + tPlane.mDy * aY, mSpan / mHeight);
   const double tLayer = qMin(mLayers - 1, std::floor(tPosition));
   const int tIndex = aTarget - mCount - 1;
   int tTool = aTarget;
   // Start with the target swatch so a missing recipe has a defined fallback.
   QRgb tBlend = aLut[aTarget * 256 + aShade];
   if (tIndex >= 0)
   {
      if (tIndex >= mBands.size())
      {
         return tBlend;
      }
      const QVector<Band> &tBands = mBands.at(tIndex);
      const bool tGradient = tBands.first().mLow != 0;
      const int tStep =
          tGradient ? int(tLayer * tBands.size() / mLayers) : int(std::fmod(tLayer, double(tBands.size())));
      const Band &tBand = tBands.at(tStep);
      tTool = tBand.mTool;
      // At a distance, one pixel can cover several different physical layers.
      // Integrate their actual coverage to suppress false, oversized moire bands.
      if (mMode == Physical && !tGradient)
      {
         const double tWidth = std::hypot(tPlane.mDx, tPlane.mDy);
         if (tWidth > 1.00001)
         {
            if (tWidth >= 10)
            {
               return tBlend;
            }
            const double tStart = qMax(0., tPosition - .5 * tWidth);
            const double tEnd = qMin(mLayers, tPosition + .5 * tWidth);
            QRgb tAverage = 0;
            for (double tAt = tStart; tAt < tEnd; )
            {
               const double tNext = qMin(tEnd, std::floor(tAt) + 1.);
               const int tRow = int(std::fmod(std::floor(tAt), double(tBands.size())));
               const QRgb tColor = aLut[tBands.at(tRow).mTool * 256 + aShade];
               tAverage = interpolate(tAverage, tColor, qRound(255 * (tNext - tAt) / (tNext - tStart)));
               tAt = tNext;
            }
            return tAverage;
         }
      }
      if (tGradient)
      {
         tBlend = interpolate(aLut[tBand.mLow * 256 + aShade], aLut[tBand.mHigh * 256 + aShade], tBand.mFraction);
      }
   }
   // At full physical contrast the deposited spool supplies the entire color.
   if (mMode == Physical && tIndex >= 0)
   {
      return aLut[tTool * 256 + aShade];
   }
   if (tPlane.mDetail <= 0)
   {
      return tBlend;
   }
   const double tEdge = 2 * (tPosition - tLayer) - 1;
   const double tRidge = 1. - .22 * tPlane.mWall * tEdge * tEdge;
   const int tLight = qBound(1, qRound(tRidge * aShade), 255);
   const float tContrast = tIndex < 0 ? 1.f : 1 - tPlane.mWall * (1 - mContrast.at(tTool));
   return interpolate(tBlend, aLut[tTool * 256 + tLight], qRound(255 * tPlane.mDetail * tContrast));
}
} // namespace ColorMapper
// UNCLASSIFIED

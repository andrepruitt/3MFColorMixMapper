// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file LayerPreview.hpp
 * @brief Declare the interface to resolve visible filament layers on the mapped surface.
 * @date 2026-12-25
 *
 * @details A screen sample intersects the selected triangle plane. Height selects a deposition layer
 *    and the projected pixel size controls how much detail is visible.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#ifndef COLORMAPPER_LAYERPREVIEW_HPP
#define COLORMAPPER_LAYERPREVIEW_HPP

#include "Project.hpp"

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Projection used to recover model height from the visible triangle at a sample.
 *
 * @details The basis maps between screen samples and mesh coordinates without storing a depth image
 *    per preview.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct LayerCamera
{
   QVector3D mRight, mUp, mEye, mCenter, mExtent;
   float mScale = 1, mX = 0, mY = 0, mSamples = 1;
};

//------------------------------------------------------------------------------
/**
 * @brief Resolve visible filament layers on the mapped surface.
 *
 * @details A screen sample intersects the selected triangle plane. Height selects a deposition layer
 *    and the projected pixel size controls how much detail is visible.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class LayerPreview
{
public:
   // A deliberately exaggerated display thickness, independent of the nozzle.
   static constexpr double DefaultHeight = 10.0;
   enum Mode
   {
      Blended,
      Physical,
      Realistic
   };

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
   void configure(Mode aMode, double aHeight, int aAxis);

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
   bool enabled() const;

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
   double height() const;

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
   Mode mode() const;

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
   void prepare(const LayerCamera &aCamera, int aCount, const QJsonArray &aMixes, const OpticalWeights &aWeights);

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
   QRgb sample(const Face &aFace, int aId, int aX, int aY, int aTarget, int aShade, const QRgb *aLut);

private:
   //------------------------------------------------------------------------------
   /**
    * @brief Physical tool and interpolation data for one entry in a deposition sequence.
    *
    * @details Fixed blends repeat a sequence of spool IDs. Gradient bands additionally carry the
    *    neighboring swatches and interpolation weight.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Band
   {
      quint8 mTool;
      quint8 mLow;
      quint8 mHigh;
      quint8 mFraction;
   };

   //------------------------------------------------------------------------------
   /**
    * @brief Cached height coefficients for a projected face.
    *
    * @details A matching face ID permits reuse of the two slopes. A different ID in the same cache
    *    slot forces projection again.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Plane
   {
      int mId = 0;
      double mBase = 0, mDx = 0, mDy = 0;
      float mDetail = 0, mWall = 0;
   };

   //------------------------------------------------------------------------------
   /**
    * @brief Distribute the desired spool shares by accumulating each component's deficit.
    *
    * @details Accumulate the share owed to each spool and spend one unit on the largest debt. A
    *    balanced cycle can repeat exactly.
    *
    * @param aParts Physical components with relative weights.
    *
    * @return Repeating sequence of physical spool IDs.
    */
   //------------------------------------------------------------------------------
   static QVector<Band> fixedBands(const QJsonArray &aParts);

   //------------------------------------------------------------------------------
   /**
    * @brief Dither between adjacent color stops in the requested height interval.
    *
    * @details Move through ordered color stops and carry fractional contributions forward between
    *    layers.
    *
    * @param aMix Gradient and optional height bounds.
    *
    * @return Height-indexed spool choices and neighboring stops.
    */
   //------------------------------------------------------------------------------
   QVector<Band> gradientBands(const QJsonObject &aMix) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Intersect orthographic rays with a triangle plane once per visible face.
    *
    * @details The height at a pixel is affine over one triangle. Cache the base and two slopes instead
    *    of repeating the ray intersection.
    *
    * @param aPlane Cached height coefficients for the current face.
    * @param aFace Visible world-space triangle.
    * @param aId One-based face ID in the picking buffer.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void project(Plane &aPlane, const Face &aFace, int aId) const;

   LayerCamera mCamera;
   Mode mMode = Blended;
   int mAxis = 2, mCount = 0;
   double mHeight = DefaultHeight, mCachedHeight = 0, mSpan = 0, mLayers = 0;
   QJsonArray mRecipes;
   QVector<QVector<Band>> mBands;
   QVector<float> mContrast;
   Plane mPlanes[256];
};
} // namespace ColorMapper
#endif
// UNCLASSIFIED

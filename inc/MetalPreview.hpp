// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MetalPreview.hpp
 * @brief Declare the interface to resolve visible faces with Metal on macOS.
 * @date 2026-12-25
 *
 * @details The shader writes a packed integer per visible sample. Shared CPU code applies the two
 *    palettes and interprets picks.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_METALPREVIEW_HPP
#define COLORMAPPER_METALPREVIEW_HPP

#include "Scene.hpp"
#include <QSize>
#include <memory>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Offscreen Metal rasterizer.
 *
 * @details Keep Apple types out of the Qt and moc headers.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class MetalPreview
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize MetalPreview for offscreen triangle rendering.
    *
    * @details Device resources are kept in private state so callers need no Objective-C types.
    *
    * @param None.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   MetalPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by MetalPreview.
    *
    * @details The private state owns the Objective-C references associated with this renderer.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~MetalPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Discard cached GPU geometry before replacing the scene.
    *
    * @details Discard the current mesh when the project changes but retain reusable device state.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void clearMesh();

   //------------------------------------------------------------------------------
   /**
    * @brief Render face IDs and lighting for picking and recoloring both previews.
    *
    * @details A failed GPU operation returns control to the software preview.
    *
    * @param aFaces Triangles in scene order.
    * @param aSize Render target size in pixels.
    * @param aCenter Projection center.
    * @param aRight Camera right vector.
    * @param aUp Camera up vector.
    * @param aEye Viewing direction.
    * @param aLight Lighting direction.
    * @param aScale Projection scale.
    * @param aX Horizontal origin in pixels.
    * @param aY Vertical origin in pixels.
    * @param aRadius Scene bounding radius in model units.
    * @param aPixels Output buffer of packed face and shade values.
    *
    * @return True when the output buffer contains the rendered face IDs and shading.
    */
   //------------------------------------------------------------------------------
   bool draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter, const QVector3D &aRight,
             const QVector3D &aUp, const QVector3D &aEye, const QVector3D &aLight, float aScale, float aX, float aY,
             float aRadius, quint32 *aPixels);

private:
   struct State;
   std::unique_ptr<State> mState;
};
} // namespace ColorMapper

#endif // COLORMAPPER_METALPREVIEW_HPP

// UNCLASSIFIED

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file OpenGLPreview.hpp
 * @brief Declare the interface to resolve visible faces with an offscreen OpenGL context.
 * @date 2026-12-25
 *
 * @details The Linux renderer uses integer pixels for picking. The shared preview can fall back to
 *    software when a context is unavailable.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_OPENGLPREVIEW_HPP
#define COLORMAPPER_OPENGLPREVIEW_HPP

#include "Scene.hpp"
#include <QSize>
#include <memory>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Offscreen OpenGL 3.3 rasterizer.
 *
 * @details Keep EGL types out of the Qt and moc headers.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class OpenGLPreview
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize OpenGLPreview for offscreen triangle rendering.
    *
    * @details Hide OpenGL handles from the cross-platform widget interface.
    *
    * @param None.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   OpenGLPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by OpenGLPreview.
    *
    * @details The state object owns cleanup of the offscreen resources.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~OpenGLPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Discard cached GPU geometry before replacing the scene.
    *
    * @details Invalidate uploaded positions when a new model replaces the current scene.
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
    * @details A failed hardware pass allows the shared view to use its software implementation.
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

#endif // COLORMAPPER_OPENGLPREVIEW_HPP

// UNCLASSIFIED

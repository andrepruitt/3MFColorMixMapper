// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file OpenGLPreview.hpp */

#ifndef COLORMAPPER_OPENGLPREVIEW_HPP
#define COLORMAPPER_OPENGLPREVIEW_HPP

#include "Scene.hpp"
#include <QSize>
#include <memory>

namespace ColorMapper
{
/** Offscreen OpenGL 3.3 rasterizer. Keep EGL types out of the Qt and moc headers. */
class OpenGLPreview
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize OpenGLPreview for offscreen triangle rendering.
    */
   //------------------------------------------------------------------------------
   OpenGLPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by OpenGLPreview.
    */
   //------------------------------------------------------------------------------
   ~OpenGLPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Discard cached GPU geometry before replacing the scene.
    */
   //------------------------------------------------------------------------------
   void clearMesh();

   //------------------------------------------------------------------------------
   /**
    * @brief Render face IDs and lighting for picking and recoloring both previews.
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

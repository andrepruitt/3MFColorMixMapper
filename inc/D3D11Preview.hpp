// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file D3D11Preview.hpp */

#ifndef COLORMAPPER_D3D11PREVIEW_HPP
#define COLORMAPPER_D3D11PREVIEW_HPP

#include "Scene.hpp"
#include <QSize>
#include <memory>

namespace ColorMapper
{
/** Offscreen Direct3D 11 rasterizer. Keep Windows types out of the Qt and moc headers. */
class D3D11Preview
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize D3D11Preview for offscreen triangle rendering.
    */
   //------------------------------------------------------------------------------
   D3D11Preview();

   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by D3D11Preview.
    */
   //------------------------------------------------------------------------------
   ~D3D11Preview();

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

#endif // COLORMAPPER_D3D11PREVIEW_HPP

// UNCLASSIFIED

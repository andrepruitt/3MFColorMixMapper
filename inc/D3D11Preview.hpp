// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file D3D11Preview.hpp
 * @brief Declare the interface to resolve visible faces with Direct3D 11 on Windows.
 * @date 2026-12-25
 *
 * @details The render target carries integer face identifiers and lighting. The common preview applies
 *    palette changes after readback.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_D3D11PREVIEW_HPP
#define COLORMAPPER_D3D11PREVIEW_HPP

#include "Scene.hpp"
#include <QSize>
#include <memory>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Offscreen Direct3D 11 rasterizer.
 *
 * @details Keep Windows types out of the Qt and moc headers.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class D3D11Preview
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize D3D11Preview for offscreen triangle rendering.
    *
    * @details Keep device objects behind the private state so platform headers stay out of the common
    *    view.
    *
    * @param None.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   D3D11Preview();

   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by D3D11Preview.
    *
    * @details Releasing the private state drops its device references.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~D3D11Preview();

   //------------------------------------------------------------------------------
   /**
    * @brief Discard cached GPU geometry before replacing the scene.
    *
    * @details The next frame must upload the replacement geometry.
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
    * @details Report failure to the shared view so software rasterization can take over.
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

#endif // COLORMAPPER_D3D11PREVIEW_HPP

// UNCLASSIFIED

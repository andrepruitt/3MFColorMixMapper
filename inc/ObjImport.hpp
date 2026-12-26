// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ObjImport.hpp
 * @brief Declare the interface to convert Wavefront polygons and materials into painted geometry.
 * @date 2026-12-25
 *
 * @details Vertex positions and texture coordinates have independent indices. Preserve the association
 *    at every corner while triangulating a polygon.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#ifndef COLORMAPPER_OBJIMPORT_HPP
#define COLORMAPPER_OBJIMPORT_HPP

#include "Project.hpp"
#include "StudioModel.hpp"
#include <array>

namespace ColorMapper
{
namespace StudioImport
{
using ObjTools = std::array<int, 3>;

//------------------------------------------------------------------------------
/**
 * @brief Indexed geometry for one imported OBJ mesh.
 *
 * @details Vertex positions and texture coordinates have independent indices. Preserve the association
 *    at every corner while triangulating a polygon.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct ObjMesh
{
   Object mObject;
   QVector<ObjTools> mTools;
};

//------------------------------------------------------------------------------
/**
 * @brief Resolve OBJ indices and local sidecars before encoding filament paint.
 *
 * @details Use a fresh reader per file so positions and material names never leak across projects.
 *
 * @param aPath Source model path.
 * @param aProject Receives material names, author colors and import notes.
 * @param aProgress Optional progress receiver.
 *
 * @return Nonempty meshes with one triplet of tool IDs per triangle.
 * @throws std::runtime_error If geometry is invalid or exceeds import limits.
 */
//------------------------------------------------------------------------------
QVector<ObjMesh> parseObj(const QString &aPath, Project &aProject, LoadProgress *aProgress);
} // namespace StudioImport
} // namespace ColorMapper
#endif
// UNCLASSIFIED

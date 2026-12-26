// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Scene.hpp
 * @brief Expand a build into world-space preview faces.
 * @date 2026-12-25
 *
 * @details A single mesh can be instantiated more than once. Paint leaf identities follow the stored
 *    mesh while face positions follow each instance.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_SCENE_HPP
#define COLORMAPPER_SCENE_HPP

#include "LoadProgress.hpp"
#include <QBitArray>
#include <QHash>
#include <QSet>
#include <QString>
#include <QVector3D>
#include <QVector>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief World-space surface, with one source tool per painted region.
 *
 * @details The leaf links a rendered patch to its stored paint record. Several build instances may
 *    therefore share a leaf number.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Face
{
   QVector3D mA, mB, mC;
   int mTool;
   int mLeaf;   // One-based XML paint leaf, including unpainted triangles.
   int mVolume; // First leaf of this volume, independent of world position.
};
using PartEdits = QHash<int, int>; // XML paint leaf -> physical or virtual destination

//------------------------------------------------------------------------------
/**
 * @brief Expand a build into world-space preview faces.
 *
 * @details The vector order determines the face IDs packed by the renderer. Replacing a scene
 *    invalidates prior picks.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Scene
{
   // Picking uses a zero-based index into this array. A repeated mesh can
   // produce several world-space faces with the same underlying XML leaf.
   // Only the leaf number survives a save and is suitable as a PartEdits key.
   QVector<Face> mFaces;
   QString mWarning;
   QSet<int> mPaintedTools;

   //------------------------------------------------------------------------------
   /**
    * @brief Find the editable surface connected to the selected triangle.
    *
    * @details Selection is constrained by connectivity and source identity rather than color alone.
    *
    * @param aFace Triangle index.
    *
    * @return Mask of faces belonging to the clicked component.
    */
   //------------------------------------------------------------------------------
   QBitArray connectedPart(int aFace) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Build world-space geometry.
    *
    * @details A preview failure is recorded in mWarning so callers can distinguish it from a missing
    *    tool assignment. Discard partially decoded faces if the mesh cannot be represented and retain
    *    a diagnostic.
    *
    * @param aModel Model XML data.
    * @param aConfig Object and volume metadata.
    * @param aProgress Optional progress receiver.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void read(const QByteArray &aModel, const QByteArray &aConfig, LoadProgress *aProgress = nullptr);
};

} // namespace ColorMapper

#endif // COLORMAPPER_SCENE_HPP

// UNCLASSIFIED

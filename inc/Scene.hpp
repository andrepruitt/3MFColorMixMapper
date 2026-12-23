// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Scene.hpp */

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
/** World-space surface, with one source tool per painted region. */
struct Face
{
   QVector3D mA, mB, mC;
   int mTool;
   int mLeaf;   // One-based XML paint leaf, including unpainted triangles.
   int mVolume; // First leaf of this volume, independent of world position.
};
using PartEdits = QHash<int, int>; // XML paint leaf -> physical printer tool
struct Scene
{
   QVector<Face> mFaces;
   QString mWarning;
   QSet<int> mPaintedTools;
   /**
    * @param aFace Triangle index.
    * @return Mask of faces belonging to the clicked component.
    */
   QBitArray connectedPart(int aFace) const;
   /**
    * Resolve model geometry and painted leaves in world coordinates.
    * @param aModel Model XML data.
    * @param aConfig Object and volume metadata.
    * @param aProgress Optional progress receiver.
    */
   void read(const QByteArray &aModel, const QByteArray &aConfig, LoadProgress *aProgress = nullptr);
};

} // namespace ColorMapper

#endif // COLORMAPPER_SCENE_HPP

// UNCLASSIFIED

#pragma once
#include <QBitArray>
#include <QHash>
#include <QSet>
#include <QString>
#include <QVector3D>
#include <QVector>

/** Called on the file worker thread. Percentages are weighted by operation stage. */
class LoadProgress
{
public:
  virtual ~LoadProgress() = default;
  virtual void report(int aPercent, const QString &aStage) = 0;
};

/** World-space surface, with one source tool per painted region. */
struct Face
{
  QVector3D a, b, c;
  int tool;
  int leaf;   // One-based XML paint leaf, including unpainted triangles.
  int volume; // First leaf of this volume, independent of world position.
};
using PartEdits = QHash<int, int>; // XML paint leaf -> physical printer tool
struct Scene
{
  QVector<Face> faces;
  QString warning;
  QSet<int> paintedTools;
  QBitArray connectedPart(int aFace) const;
  void read(const QByteArray &aModel, const QByteArray &aConfig,
            LoadProgress *aProgress = nullptr);
};

/** Lazily index the last source and volume picked in the preview.
 * The snapshot shares Qt's face storage until the mesh changes. */
class PartIndex
{
public:
  QBitArray select(const Scene &aScene, int aFace);

private:
  QVector<Face> mFaces;
  QVector<int> mLabels;
};

#pragma once
#include "Scene.h"
#include <QSize>
#include <memory>

/** Offscreen Direct3D 11 rasterizer. Keep Windows types out of the Qt and moc headers. */
class D3D11Preview
{
public:
  D3D11Preview();
  ~D3D11Preview();
  void clearMesh();
  bool draw(const QVector<Face> &aFaces, const QSize &aSize, const QVector3D &aCenter,
            const QVector3D &aRight, const QVector3D &aUp, const QVector3D &aEye,
            const QVector3D &aLight, float aScale, float aX, float aY, float aRadius,
            quint32 *aPixels);

private:
  struct State;
  std::unique_ptr<State> mState;
};

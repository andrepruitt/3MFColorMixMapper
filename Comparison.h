#pragma once
#include "PrinterProfiles.h"
#include "ColorMix.h"
#ifdef INDX_METAL
#include "MetalPreview.h"
using PreviewGpu = MetalPreview;
#elif defined(INDX_D3D11)
#include "D3D11Preview.h"
using PreviewGpu = D3D11Preview;
#elif defined(INDX_OPENGL)
#include "OpenGLPreview.h"
using PreviewGpu = OpenGLPreview;
#endif
#include <QImage>
#include <QTimer>
#include <QUndoStack>
#include <QWidget>

/** Two orthographic views sharing one camera and one visibility buffer. */
class Comparison : public QWidget
{
  Q_OBJECT
public:
  explicit Comparison(QWidget *aParent);
  static QImage thumbnail(const Scene &aScene, const Palette &aColors);
  void setScene(const Scene &aScene, const PartEdits &aEdits = PartEdits());
  void setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap);
  void initializeProfiles(const PrinterProfiles &aProfiles) { mProfiles = aProfiles; }
  const PrinterProfiles &profiles() const { return mProfiles; }
  void configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles);
  void configure(const Palette &aSource, const Palette &aRack);
  const Palette &sourceColors() const { return mSource; }
  const QJsonArray &mixes() const { return mMixes; }
  void initializeMixes(const QJsonArray &aMixes) { mMixes = aMixes; }
  static Mapping initialMapping(const Project &aProject, const Palette &aSources,
                                const Palette &aRack, const QJsonArray &aMixes);
  bool resetMapping(const Project &aProject);
  ColorMix::Mode matchMode() const { return mMatchMode; }
  void resetAndMatch(const Project &aProject, ColorMix::Mode aMode);
  void autoMatch(const Project &aProject, const Palette &aSource, ColorMix::Mode aMode);
  void changeMixes(const QJsonArray &aMixes);
  const Palette &printerColors() const { return mRack; }
  int restoreAuthorColors(const Palette &aFileColors);
  void changeColor(int aTool, bool aPrinter, const QColor &aColor);
  void resetView();
  void setPanMode(bool enabled) { mPanMode = enabled; }
  void zoomIn() { zoomBy(1.); }
  bool usingGpu() const { return mUsingGpu; }
  void setPartMode(bool aEnabled);
  bool hasPart() const { return mSeed >= 0; }
  void assignPart(int aTarget);
  void clearParts();
  const Mapping &mapping() const { return mMap; }
  void changeMapping(const Mapping &aNew, const QString &aDescription);
  QUndoStack &history() { return mHistory; }
  int visibleFace(const QPoint &aPosition, bool aRight) const;
  int destination(int aFace) const;
  int partTarget() const { return hasPart() ? destination(mSeed) : 0; }
  const PartEdits &edits() const { return mEdits; }
  QSet<int> targetsFor(int aSource) const;
  void selectTool(int aNumber, bool aPrinter);
  int selectedTool() const { return mSelected; }
  bool printerSelection() const { return mPrinter; }

signals:
  /** Emitted once per scene after drawing both panes, including warning text. */
  void previewsPainted();
  void configurationChanged();
  void swatchChanged(int aTool, bool aPrinter, const QColor &aColor);
  void mappingChanged();
  void partEditsChanged(bool aHasEdits);
  void toolSelected(int aNumber, bool aPrinter);
  void sharedMesh();
  void originalPicked(int aSource);

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void mouseDoubleClickEvent(QMouseEvent *) override;
  void wheelEvent(QWheelEvent *) override;

private:
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
  PreviewGpu mGpu;
#endif
  bool mUsingGpu = false;
  bool mFirstPaintPending = false;
  QTimer mSettle;
  float mMotionScale = 1;
  void settle();
  void render(QSize aSize, float aScale = 2);
  struct FaceStyle
  {
    int source;
    quint8 target;
    bool active;
  };
  QVector<FaceStyle> mStyles;
  QVector<int> mVisibleFaces;
  void recolor();
  void pick(const QPoint &aPosition);
  bool hasUnknown() const;
  QRect paneRect(int aPane) const;
  int mSelected = 0;
  bool mPrinter = false;
  bool mClick = false;
  void drawAxes(QPainter &p, QPoint center) const;
  QImage mBackdrop;
  bool mPanMode = false;
  void zoomBy(double steps);
  QPoint mPress;
  Scene mScene;
  PrinterProfiles mProfiles;
  Palette mSource, mRack;
  QJsonArray mMixes;
  Mapping mMap;
  QVector3D mCenter, mExtent;
  float mRadius = 1, mYaw = 0, mTilt = 0, mZoom = 1;
  QPointF mLast, mPan;
  // The high bits identify a face, the low byte is its illumination.
  QVector<quint32> mPixels;
  bool mPartMode = false;
  int mSeed = -1;
  QBitArray mPart;
  PartIndex mPartIndex;
  class ConfigurationCommand;
  class ColorCommand;
  class MappingCommand;
  class PartCommand;
  Palette openingColors(const Project &aProject) const;
  ColorMix::Mode mMatchMode = ColorMix::Mode::Needed;
  PartEdits mEdits;
  QUndoStack mHistory;
  QHash<int, QSet<int>> mLocalTargets;
  void refreshTargets();
  QImage mLeft, mRight;
  bool mDirty = true, mColorsDirty = true;
  QSet<int> mVisibleTools;
};

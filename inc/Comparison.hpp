// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Comparison.hpp */

#ifndef COLORMAPPER_COMPARISON_HPP
#define COLORMAPPER_COMPARISON_HPP

#include "PartIndex.hpp"
#include "PrinterProfiles.hpp"
#include "ColorMix.hpp"
#ifdef INDX_METAL
#include "MetalPreview.hpp"
namespace ColorMapper
{
using PreviewGpu = MetalPreview;
}
#elif defined(INDX_D3D11)
#include "D3D11Preview.hpp"
namespace ColorMapper
{
using PreviewGpu = D3D11Preview;
}
#elif defined(INDX_OPENGL)
#include "OpenGLPreview.hpp"
namespace ColorMapper
{
using PreviewGpu = OpenGLPreview;
}
#endif
#include <QImage>
#include <QTimer>
#include <QUndoStack>
#include <QWidget>

namespace ColorMapper
{
/** Two orthographic views sharing one camera and one visibility buffer. */
class Comparison : public QWidget
{
   Q_OBJECT
public:
   /**
    * Initialize Comparison for synchronized model previews.
    * @param aParent Owning Qt widget.
    */
   explicit Comparison(QWidget *aParent);
   /**
    * @param aScene Triangulated geometry.
    * @param aColors Palette indexed by tool ID.
    * @return Reduced rendering for the plate gallery.
    */
   static QImage thumbnail(const Scene &aScene, const Palette &aColors);
   /**
    * Replace preview geometry and invalidate the previous visibility buffer.
    * @param aScene Triangulated geometry.
    * @param aEdits Per-leaf overrides.
    */
   void setScene(const Scene &aScene, const PartEdits &aEdits = PartEdits());
   /**
    * Install both palettes and the whole-tool assignments.
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    * @param aMap Source-to-destination assignments.
    */
   void setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap);
   /**
    * Seed the printer selection before recording undo commands.
    * @param aProfiles Saved printers and active index.
    */
   void initializeProfiles(const PrinterProfiles &aProfiles);
   /**
    * @return Printer profiles and active selection.
    */
   const PrinterProfiles &profiles() const;
   /**
    * Record palette and printer changes as one undo step.
    * @param aSource Editable source colors.
    * @param aProfiles Saved printers and active index.
    */
   void configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles);
   /**
    * Update the editable source colors and physical rack.
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    */
   void configure(const Palette &aSource, const Palette &aRack);
   /**
    * @return Editable colors keyed by source ID.
    */
   const Palette &sourceColors() const;
   /**
    * @return Current virtual tool recipes in destination order.
    */
   const QJsonArray &mixes() const;
   /**
    * Install the initial recipes without recording an edit.
    * @param aMixes Ordered virtual tool recipes.
    */
   void initializeMixes(const QJsonArray &aMixes);
   /**
    * @param aProject Project being processed.
    * @param aSources Source palette.
    * @param aRack Physical slot colors.
    * @param aMixes Ordered virtual tool recipes.
    * @return Opening assignments for this project and rack.
    */
   static Mapping initialMapping(const Project &aProject, const Palette &aSources, const Palette &aRack,
                                 const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());
   /** Recompute the active optical factors after profile, color or history changes. */
   OpticalWeights optics() const;
   /** Set the loaded plate's immutable optical inputs. */
   void setOptics(const FilamentOptics &aInput, bool aEnabled = true);
   /**
    * @param aProject Project being processed.
    * @return Restore opening assignments and refresh the controls.
    */
   bool resetMapping(const Project &aProject);
   /**
    * @return Policy used to generate virtual destinations.
    */
   ColorMix::Mode matchMode() const;
   /**
    * Restore opening colors and rematch in one undo step.
    * @param aProject Project being processed.
    * @param aMode Virtual color policy.
    */
   void resetAndMatch(const Project &aProject, ColorMix::Mode aMode);
   /**
    * Compute new destinations using the active color policy.
    * @param aProject Project being processed.
    * @param aSource Editable source colors.
    * @param aMode Virtual color policy.
    */
   void autoMatch(const Project &aProject, const Palette &aSource, ColorMix::Mode aMode);
   /**
    * Record the revised virtual tools and dependent assignments together.
    * @param aMixes Ordered virtual tool recipes.
    */
   void changeMixes(const QJsonArray &aMixes);
   /**
    * @return Loaded printer colors.
    */
   const Palette &printerColors() const;
   /**
    * @param aFileColors Original file palette.
    * @return Number of source colors restored from the file.
    */
   int restoreAuthorColors(const Palette &aFileColors);
   /**
    * Record a single swatch edit in the undo history.
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    */
   void changeColor(int aTool, bool aPrinter, const QColor &aColor);
   /**
    * Return the camera to its initial orientation and scale.
    */
   void resetView();
   /**
    * Choose whether a left drag pans or orbits the camera.
    * @param aEnabled Whether to enable this mode.
    */
   void setPanMode(bool aEnabled);
   /**
    * Increase magnification in both panes.
    */
   void zoomIn();
   /**
    * @return True if the current visibility buffer was rendered on the GPU.
    */
   bool usingGpu() const;
   /**
    * Limit the next selection to a connected part.
    * @param aEnabled Whether to enable this mode.
    */
   void setPartMode(bool aEnabled);
   /**
    * @return True if a connected part is selected.
    */
   bool hasPart() const;
   /**
    * Override the destination of the selected component.
    * @param aTarget Destination tool ID.
    */
   void assignPart(int aTarget);
   /**
    * Restore whole-tool assignments for all edited components.
    */
   void clearParts();
   /**
    * @return Current destination for each source tool.
    */
   const Mapping &mapping() const;
   /**
    * Record a replacement assignment table as one undo step.
    * @param aNew Revised assignment table.
    * @param aDescription Undo history label.
    */
   void changeMapping(const Mapping &aNew, const QString &aDescription);
   /**
    * @return Undo stack shared by palette, profile and assignment edits.
    */
   QUndoStack &history();
   /**
    * @param aPosition Position in widget coordinates.
    * @param aRight True for the mapped preview.
    * @return Index of the frontmost triangle or -1 for background.
    */
   int visibleFace(const QPoint &aPosition, bool aRight) const;
   /**
    * @param aFace Triangle index.
    * @return Effective tool for the face after applying local overrides.
    */
   int destination(int aFace) const;
   /**
    * @return Destination for the selected part.
    */
   int partTarget() const;
   /**
    * @return Paint leaf overrides keyed by leaf ID.
    */
   const PartEdits &edits() const;
   /**
    * @param aSource Source tool ID.
    * @return Destinations used by the source, including local overrides.
    */
   QSet<int> targetsFor(int aSource) const;
   /**
    * Highlight the corresponding geometry in both panes.
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   void selectTool(int aNumber, bool aPrinter);
   /**
    * @return Highlighted tool number.
    */
   int selectedTool() const;
   /**
    * @return True if the selection refers to the destination rack.
    */
   bool printerSelection() const;

signals:
   /** Emitted once per scene after drawing both panes, including warning text. */
   void previewsPainted();
   /**
    * Notify controls that the printer configuration changed.
    */
   void configurationChanged();
   /**
    * Notify both panels of a single palette edit.
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    */
   void swatchChanged(int aTool, bool aPrinter, const QColor &aColor);
   /**
    * Notify assignment controls after the mapping changes.
    */
   void mappingChanged();
   /**
    * Notify the window after local overrides change.
    * @param aHasEdits Whether local overrides remain.
    */
   void partEditsChanged(bool aHasEdits);
   /**
    * Report the highlighted tool and its palette.
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   void toolSelected(int aNumber, bool aPrinter);
   /**
    * Notify the user when linked geometry prevents an isolated edit.
    */
   void sharedMesh();
   /**
    * Arm a source assignment after picking the original model.
    * @param aSource Source tool ID.
    */
   void originalPicked(int aSource);

protected:
   /**
    * Draw the visible area requested by Qt.
    */
   void paintEvent(QPaintEvent *) override;
   /**
    * Remember the start of a pick or camera drag.
    */
   void mousePressEvent(QMouseEvent *) override;
   /**
    * Pan or orbit both views once the drag threshold is exceeded.
    */
   void mouseMoveEvent(QMouseEvent *) override;
   /**
    * Complete a click selection or finish the drag.
    */
   void mouseReleaseEvent(QMouseEvent *) override;
   /**
    * Clear highlighting and restore the camera.
    */
   void mouseDoubleClickEvent(QMouseEvent *) override;
   /**
    * Handle wheel input without changing tool assignments.
    */
   void wheelEvent(QWheelEvent *) override;

private:
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
   PreviewGpu mGpu;
#endif
   bool mUsingGpu = false;
   bool mFirstPaintPending = false;
   QTimer mSettle;
   float mMotionScale = 1;
   /**
    * Schedule a full-resolution redraw when camera motion stops.
    */
   void settle();
   /**
    * Compute visibility and shading shared by both previews.
    * @param aSize Render target size in pixels.
    * @param aScale Projection scale.
    */
   void render(QSize aSize, float aScale = 2);
   struct FaceStyle
   {
      int mSource;
      quint8 mTarget;
      bool mActive;
   };
   QVector<FaceStyle> mStyles;
   QVector<int> mVisibleFaces;
   /**
    * Apply palette and selection changes to visible faces.
    */
   void recolor();
   /**
    * Select the frontmost surface at the click location.
    * @param aPosition Position in widget coordinates.
    */
   void pick(const QPoint &aPosition);
   /**
    * @return True if the preview contains unresolved colors.
    */
   bool hasUnknown() const;
   /**
    * @param aPane Preview pane index.
    * @return Bounds of the requested preview in widget coordinates.
    */
   QRect paneRect(int aPane) const;
   int mSelected = 0;
   bool mPrinter = false;
   bool mClick = false;
   /**
    * Draw the camera orientation indicator.
    * @param aP Painter for the preview.
    * @param aCenter Projection center.
    */
   void drawAxes(QPainter &aP, QPoint aCenter) const;
   QImage mBackdrop;
   bool mPanMode = false;
   /**
    * Scale both views while preserving the pan offset.
    * @param aSteps Number of wheel increments.
    */
   void zoomBy(double aSteps);
   QPoint mPress;
   Scene mScene;
   PrinterProfiles mProfiles;
   Palette mSource, mRack;
   FilamentOptics mOptics;
   bool mUseOptics = true;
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
   /**
    * @param aProject Project being processed.
    * @return Initial source palette for a project reset.
    */
   Palette openingColors(const Project &aProject) const;
   ColorMix::Mode mMatchMode = ColorMix::Mode::Needed;
   PartEdits mEdits;
   QUndoStack mHistory;
   QHash<int, QSet<int>> mLocalTargets;
   /**
    * Recompute the destination palette after rack or recipe edits.
    */
   void refreshTargets();
   QImage mLeft, mRight;
   bool mDirty = true, mColorsDirty = true;
   QSet<int> mVisibleTools;

   void buildShades(QVector<QRgb> (&aLut)[2][2], const Palette &aTargets, const QVector<QColor> &aPalette);
   void prepareBackdrop(int aWidth);
   void drawFrame(QPainter &aPainter, int aPane, int aX, int aWidth);
   void drawSelection(QPainter &aPainter, int aPane, int aX, int aWidth);
};
} // namespace ColorMapper

#endif // COLORMAPPER_COMPARISON_HPP

// UNCLASSIFIED

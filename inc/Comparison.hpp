// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Comparison.hpp */

#ifndef COLORMAPPER_COMPARISON_HPP
#define COLORMAPPER_COMPARISON_HPP

#include "PartIndex.hpp"
#include "LayerPreview.hpp"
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
   //------------------------------------------------------------------------------
   /**
    * @brief Change only the mapped preview, leaving assignments and export untouched.
    *
    * @param aMode Blended, physical layers or realistic.
    * @param aHeight Preview layer height in millimeters.
    * @param aAxis Build direction, 0 for X, 1 for Y or 2 for Z.
    */
   //------------------------------------------------------------------------------
   void setLayerPreview(LayerPreview::Mode aMode, double aHeight, int aAxis);
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize Comparison for synchronized model previews.
    *
    * @param aParent Owning Qt widget.
    */
   //------------------------------------------------------------------------------
   explicit Comparison(QWidget *aParent);

   //------------------------------------------------------------------------------
   /**
    * @brief Render a plate independently of the interactive camera.
    *
    * @param aScene Triangulated geometry.
    * @param aColors Palette indexed by tool ID.
    * @return Plate image, or a null image if there is no visible geometry.
    */
   //------------------------------------------------------------------------------
   static QImage thumbnail(const Scene &aScene, const Palette &aColors);

   //------------------------------------------------------------------------------
   /**
    * @brief Replace preview geometry and invalidate the previous visibility buffer.
    *
    * @param aScene Triangulated geometry.
    * @param aEdits Per-leaf overrides.
    */
   //------------------------------------------------------------------------------
   void setScene(const Scene &aScene, const PartEdits &aEdits = PartEdits());

   //------------------------------------------------------------------------------
   /**
    * @brief Install both palettes and the whole-tool assignments.
    *
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    * @param aMap Source-to-destination assignments.
    */
   //------------------------------------------------------------------------------
   void setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap);

   //------------------------------------------------------------------------------
   /**
    * @brief Seed the printer selection before recording undo commands.
    *
    * @param aProfiles Saved printers and active index.
    */
   //------------------------------------------------------------------------------
   void initializeProfiles(const PrinterProfiles &aProfiles);

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the printer collection and its active index.
    *
    * @return Printer profiles and active selection.
    */
   //------------------------------------------------------------------------------
   const PrinterProfiles &profiles() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Record palette and printer changes as one undo step.
    *
    * @param aSource Editable source colors.
    * @param aProfiles Saved printers and active index.
    */
   //------------------------------------------------------------------------------
   void configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles);

   //------------------------------------------------------------------------------
   /**
    * @brief Update the editable source colors and physical rack.
    *
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    */
   //------------------------------------------------------------------------------
   void configure(const Palette &aSource, const Palette &aRack);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the working palette, which may differ from the author's colors.
    *
    * @return Editable colors keyed by source ID.
    */
   //------------------------------------------------------------------------------
   const Palette &sourceColors() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect recipes in the order used by the destination controls.
    *
    * @return Current virtual tool recipes in destination order.
    */
   //------------------------------------------------------------------------------
   const QJsonArray &mixes() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Install the initial recipes without recording an edit.
    *
    * @param aMixes Ordered virtual tool recipes.
    */
   //------------------------------------------------------------------------------
   void initializeMixes(const QJsonArray &aMixes);

   //------------------------------------------------------------------------------
   /**
    * @brief Compute the baseline assignments used when opening or resetting a project.
    *
    * @param aProject Project being processed.
    * @param aSources Source palette.
    * @param aRack Physical slot colors.
    * @param aMixes Ordered virtual tool recipes.
    * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
    * @return Opening assignments for this project and rack.
    */
   //------------------------------------------------------------------------------
   static Mapping initialMapping(const Project &aProject, const Palette &aSources, const Palette &aRack,
                                 const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the current rack's optical correction factors.
    *
    * @return Slot multipliers, or an empty map when optical correction is disabled.
    */
   //------------------------------------------------------------------------------
   OpticalWeights optics() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Select the project's optical inputs and enable or bypass their contribution.
    *
    * @param aInput Optical hints from the current project.
    * @param aEnabled True to enable optical correction.
    */
   //------------------------------------------------------------------------------
   void setOptics(const FilamentOptics &aInput, bool aEnabled = true);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore opening colors and assignments as one undoable edit.
    *
    * @param aProject Project being processed.
    * @return True if the reset changed the document and added an undo command.
    */
   //------------------------------------------------------------------------------
   bool resetMapping(const Project &aProject);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the current policy for creating virtual destinations.
    *
    * @return Policy used to generate virtual destinations.
    */
   //------------------------------------------------------------------------------
   ColorMix::Mode matchMode() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore opening colors and rematch in one undo step.
    *
    * @param aProject Project being processed.
    * @param aMode Virtual color policy.
    */
   //------------------------------------------------------------------------------
   void resetAndMatch(const Project &aProject, ColorMix::Mode aMode);

   //------------------------------------------------------------------------------
   /**
    * @brief Compute new destinations using the active color policy.
    *
    * @param aProject Project being processed.
    * @param aSource Editable source colors.
    * @param aMode Virtual color policy.
    */
   //------------------------------------------------------------------------------
   void autoMatch(const Project &aProject, const Palette &aSource, ColorMix::Mode aMode);

   //------------------------------------------------------------------------------
   /**
    * @brief Record the revised virtual tools and dependent assignments together.
    *
    * @param aMixes Ordered virtual tool recipes.
    */
   //------------------------------------------------------------------------------
   void changeMixes(const QJsonArray &aMixes);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the physical rack without appending virtual colors.
    *
    * @return Loaded printer colors.
    */
   //------------------------------------------------------------------------------
   const Palette &printerColors() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore available file colors while preserving entries without author data.
    *
    * @param aFileColors Original file palette.
    * @return Number of source colors restored from the file.
    */
   //------------------------------------------------------------------------------
   int restoreAuthorColors(const Palette &aFileColors);

   //------------------------------------------------------------------------------
   /**
    * @brief Record a single swatch edit in the undo history.
    *
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    */
   //------------------------------------------------------------------------------
   void changeColor(int aTool, bool aPrinter, const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Return the camera to its initial orientation and scale.
    */
   //------------------------------------------------------------------------------
   void resetView();

   //------------------------------------------------------------------------------
   /**
    * @brief Choose whether a left drag pans or orbits the camera.
    *
    * @param aEnabled Whether to enable this mode.
    */
   //------------------------------------------------------------------------------
   void setPanMode(bool aEnabled);

   //------------------------------------------------------------------------------
   /**
    * @brief Increase magnification in both panes.
    */
   //------------------------------------------------------------------------------
   void zoomIn();

   //------------------------------------------------------------------------------
   /**
    * @brief Identify which renderer produced the current picking buffer.
    *
    * @return True if the current visibility buffer was rendered on the GPU.
    */
   //------------------------------------------------------------------------------
   bool usingGpu() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Limit the next selection to a connected part.
    *
    * @param aEnabled Whether to enable this mode.
    */
   //------------------------------------------------------------------------------
   void setPartMode(bool aEnabled);

   //------------------------------------------------------------------------------
   /**
    * @brief Check whether a picked face anchors a local selection.
    *
    * @return True if a connected part is selected.
    */
   //------------------------------------------------------------------------------
   bool hasPart() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Override the destination of the selected component.
    *
    * @param aTarget Destination tool ID.
    */
   //------------------------------------------------------------------------------
   void assignPart(int aTarget);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore whole-tool assignments for all edited components.
    */
   //------------------------------------------------------------------------------
   void clearParts();

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect whole-tool assignments before per-leaf overrides.
    *
    * @return Current destination for each source tool.
    */
   //------------------------------------------------------------------------------
   const Mapping &mapping() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Record a replacement assignment table as one undo step.
    *
    * @param aNew Revised assignment table.
    * @param aDescription Undo history label.
    */
   //------------------------------------------------------------------------------
   void changeMapping(const Mapping &aNew, const QString &aDescription);

   //------------------------------------------------------------------------------
   /**
    * @brief Access the common undo stack used by both previews.
    *
    * @return Undo stack shared by palette, profile and assignment edits.
    */
   //------------------------------------------------------------------------------
   QUndoStack &history();

   //------------------------------------------------------------------------------
   /**
    * @brief Translate a widget position into the visible scene face.
    *
    * @param aPosition Position in widget coordinates.
    * @param aRight True to sample the mapped pane, false for the original pane.
    * @return Zero-based face index, or -1 for background or a frame awaiting a full-resolution render.
    */
   //------------------------------------------------------------------------------
   int visibleFace(const QPoint &aPosition, bool aRight) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve a face through its local edit first and its source mapping second.
    *
    * @param aFace Zero-based index into the current scene's faces.
    * @return Effective tool for the face after applying local overrides.
    */
   //------------------------------------------------------------------------------
   int destination(int aFace) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the assignment at the selected seed face.
    *
    * @return Effective destination of the seed face, or zero without a selection.
    */
   //------------------------------------------------------------------------------
   int partTarget() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the overrides that will be applied during archive traversal.
    *
    * @return Paint leaf overrides keyed by leaf ID.
    */
   //------------------------------------------------------------------------------
   const PartEdits &edits() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Collect the destinations linked to a source for highlighting.
    *
    * @param aSource Source tool ID.
    * @return Destinations used by the source, including local overrides.
    */
   //------------------------------------------------------------------------------
   QSet<int> targetsFor(int aSource) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Highlight the corresponding geometry in both panes.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   //------------------------------------------------------------------------------
   void selectTool(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the selection in the tool numbering of the active pane.
    *
    * @return Highlighted tool number.
    */
   //------------------------------------------------------------------------------
   int selectedTool() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Identify which palette owns the current selection.
    *
    * @return True if the selection refers to the destination rack.
    */
   //------------------------------------------------------------------------------
   bool printerSelection() const;

signals:
   //------------------------------------------------------------------------------
   /**
    * @brief Emitted once per scene after drawing both panes, including warning text.
    */
   //------------------------------------------------------------------------------
   void previewsPainted();

   //------------------------------------------------------------------------------
   /**
    * @brief Notify controls that the printer configuration changed.
    */
   //------------------------------------------------------------------------------
   void configurationChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Notify both panels of a single palette edit.
    *
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    */
   //------------------------------------------------------------------------------
   void swatchChanged(int aTool, bool aPrinter, const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Notify assignment controls after the mapping changes.
    */
   //------------------------------------------------------------------------------
   void mappingChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Notify the window after local overrides change.
    *
    * @param aHasEdits Whether local overrides remain.
    */
   //------------------------------------------------------------------------------
   void partEditsChanged(bool aHasEdits);

   //------------------------------------------------------------------------------
   /**
    * @brief Report the highlighted tool and its palette.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   //------------------------------------------------------------------------------
   void toolSelected(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Notify the user when linked geometry prevents an isolated edit.
    */
   //------------------------------------------------------------------------------
   void sharedMesh();

   //------------------------------------------------------------------------------
   /**
    * @brief Arm a source assignment after picking the original model.
    *
    * @param aSource Source tool ID.
    */
   //------------------------------------------------------------------------------
   void originalPicked(int aSource);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visible area requested by Qt.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void paintEvent(QPaintEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Remember the start of a pick or camera drag.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void mousePressEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Pan or orbit both views once the drag threshold is exceeded.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void mouseMoveEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Complete a click selection or finish the drag.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void mouseReleaseEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Clear highlighting and restore the camera.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void mouseDoubleClickEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Handle wheel input without changing tool assignments.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void wheelEvent(QWheelEvent *) override;

private:
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
   PreviewGpu mGpu;
#endif
   bool mUsingGpu = false;
   bool mFirstPaintPending = false;
   QTimer mSettle;
   float mMotionScale = 1;

   //------------------------------------------------------------------------------
   /**
    * @brief Schedule a full-resolution redraw when camera motion stops.
    */
   //------------------------------------------------------------------------------
   void settle();

   //------------------------------------------------------------------------------
   /**
    * @brief Compute visibility and shading shared by both previews.
    *
    * @param aSize Render target size in pixels.
    * @param aScale Projection scale.
    */
   //------------------------------------------------------------------------------
   void render(QSize aSize, float aScale = 2);
   struct FaceStyle
   {
      int mSource;
      quint8 mTarget;
      bool mActive;
   };
   QVector<FaceStyle> mStyles;
   QVector<int> mVisibleFaces;

   //------------------------------------------------------------------------------
   /**
    * @brief Apply palette and selection changes to visible faces.
    */
   //------------------------------------------------------------------------------
   void recolor();

   //------------------------------------------------------------------------------
   /**
    * @brief Test the selection outline separately from deposited layer colors.
    *
    * @param aIndex Linear pixel position.
    * @param aWidth Render width.
    * @return True if a selected sample touches the edge of the selection.
    */
   //------------------------------------------------------------------------------
   bool selectionEdge(int aIndex, int aWidth) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Select the frontmost surface at the click location.
    *
    * @param aPosition Position in widget coordinates.
    */
   //------------------------------------------------------------------------------
   void pick(const QPoint &aPosition);

   //------------------------------------------------------------------------------
   /**
    * @brief Check whether an inherited or unresolved tool needs a preview notice.
    *
    * @return True if the preview contains unresolved colors.
    */
   //------------------------------------------------------------------------------
   bool hasUnknown() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Locate a model viewport within the comparison widget.
    *
    * @param aPane Preview pane index.
    * @return Bounds of the requested preview in widget coordinates.
    */
   //------------------------------------------------------------------------------
   QRect paneRect(int aPane) const;
   int mSelected = 0;
   bool mPrinter = false;
   bool mClick = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Draw the camera orientation indicator.
    *
    * @param aP Painter for the preview.
    * @param aCenter Projection center.
    */
   //------------------------------------------------------------------------------
   void drawAxes(QPainter &aP, QPoint aCenter) const;
   QImage mBackdrop;
   bool mPanMode = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Scale both views while preserving the pan offset.
    *
    * @param aSteps Number of wheel increments.
    */
   //------------------------------------------------------------------------------
   void zoomBy(double aSteps);
   QPoint mPress;
   Scene mScene;
   PrinterProfiles mProfiles;
   Palette mSource, mRack;
   LayerCamera mLayerCamera;
   LayerPreview mLayers;
   FilamentOptics mOptics;

   //------------------------------------------------------------------------------
   /**
    * @brief Calculate visual weights at the independent preview height.
    *
    * @return Estimated spool visibility for the mapped panel only.
    */
   //------------------------------------------------------------------------------
   OpticalWeights previewWeights() const;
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

   //------------------------------------------------------------------------------
   /**
    * @brief Assemble the source swatches used for a fresh mapping.
    *
    * @param aProject Project being processed.
    * @return Initial source palette for a project reset.
    */
   //------------------------------------------------------------------------------
   Palette openingColors(const Project &aProject) const;
   ColorMix::Mode mMatchMode = ColorMix::Mode::Needed;
   PartEdits mEdits;
   QUndoStack mHistory;
   QHash<int, QSet<int>> mLocalTargets;

   //------------------------------------------------------------------------------
   /**
    * @brief Recompute the destination palette after rack or recipe edits.
    */
   //------------------------------------------------------------------------------
   void refreshTargets();
   QImage mLeft, mRight;
   // Camera or geometry changes invalidate visibility. A swatch, selection
   // or assignment edit only invalidates the RGB images derived from it.
   bool mDirty = true, mColorsDirty = true;
   QSet<int> mVisibleTools;

   //------------------------------------------------------------------------------
   /**
    * @brief Prepare the two palettes at every brightness for normal and dimmed faces.
    *
    * @param aLut Output tables indexed by pane and dimming state, then by color and shade.
    * @param aTargets Physical and virtual destination colors.
    * @param aPalette Compact source palette with entry zero reserved for unknown colors.
    */
   //------------------------------------------------------------------------------
   void buildShades(QVector<QRgb> (&aLut)[2][2], const Palette &aTargets, const QVector<QColor> &aPalette);

   //------------------------------------------------------------------------------
   /**
    * @brief Reuse the floor grid until the pane dimensions change.
    *
    * @param aWidth Width of one pane in logical pixels.
    */
   //------------------------------------------------------------------------------
   void prepareBackdrop(int aWidth);

   //------------------------------------------------------------------------------
   /**
    * @brief Draw the border, orientation cues and title for one pane.
    *
    * @param aPainter Active painter for the comparison widget.
    * @param aPane Zero for the original pane or one for the mapped pane.
    * @param aX Left edge of the pane in logical pixels.
    * @param aWidth Width of one pane in logical pixels.
    */
   //------------------------------------------------------------------------------
   void drawFrame(QPainter &aPainter, int aPane, int aX, int aWidth);

   //------------------------------------------------------------------------------
   /**
    * @brief Label the selection, accounting for part overrides and multiple destinations.
    *
    * @param aPainter Active painter for the comparison widget.
    * @param aPane Zero for the original pane or one for the mapped pane.
    * @param aX Left edge of the pane in logical pixels.
    * @param aWidth Width of one pane in logical pixels.
    */
   //------------------------------------------------------------------------------
   void drawSelection(QPainter &aPainter, int aPane, int aX, int aWidth);
};
} // namespace ColorMapper

#endif // COLORMAPPER_COMPARISON_HPP

// UNCLASSIFIED

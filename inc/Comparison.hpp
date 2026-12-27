// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Comparison.hpp
 * @brief Declare the interface to display and pick matching surfaces in two preview panes.
 * @date 2026-12-25
 *
 * @details The panes share visibility and camera state. Resolve physical colors, virtual colors and
 *    local edits after identifying the visible face.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
//------------------------------------------------------------------------------
/**
 * @brief Two orthographic views sharing one camera and one visibility buffer.
 *
 * @details The panes share visibility and camera state. Resolve physical colors, virtual colors and
 *    local edits after identifying the visible face.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Comparison : public QWidget
{
   Q_OBJECT
public:
   static constexpr int BestAppearance = -1;
   //------------------------------------------------------------------------------
   /**
    * @brief Change only the mapped preview, leaving assignments and export untouched.
    *
    * @details Changing the displayed layer height must leave the stored printer recipe untouched.
    *
    * @param aMode Blended, physical layers or realistic.
    * @param aHeight Preview layer height in millimeters.
    * @param aAxis BestAppearance or a build direction (0 for X, 1 for Y or 2 for Z).
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setLayerPreview(LayerPreview::Mode aMode, double aHeight, int aAxis);

   //------------------------------------------------------------------------------
   /**
    * @brief Initialize Comparison for synchronized model previews.
    *
    * @details Both panes observe one selection model and use the same camera.
    *
    * @param aParent Owning Qt widget.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   explicit Comparison(QWidget *aParent);

   //------------------------------------------------------------------------------
   /**
    * @brief Render a plate independently of the interactive camera.
    *
    * @details Use a separate offscreen view so browsing plates cannot disturb the main camera.
    *
    * @param aScene Triangulated geometry.
    * @param aColors Palette indexed by tool ID.
    *
    * @return Plate image, or a null image if there is no visible geometry.
    */
   //------------------------------------------------------------------------------
   static QImage thumbnail(const Scene &aScene, const Palette &aColors);

   //------------------------------------------------------------------------------
   /**
    * @brief Replace preview geometry and invalidate the previous visibility buffer.
    *
    * @details Invalidate GPU buffers, picking state and geometry-dependent caches before using the new
    *    mesh.
    *
    * @param aScene Triangulated geometry.
    * @param aEdits Per-leaf overrides.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setScene(const Scene &aScene, const PartEdits &aEdits = PartEdits());

   //------------------------------------------------------------------------------
   /**
    * @brief Install both palettes and the whole-tool assignments.
    *
    * @details The palettes and the mapping form one consistent view of the current project.
    *
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    * @param aMap Source-to-destination assignments.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setColors(const Palette &aSource, const Palette &aRack, const Mapping &aMap);

   //------------------------------------------------------------------------------
   /**
    * @brief Seed the printer selection before recording undo commands.
    *
    * @details Install the saved profiles before edits begin so history belongs to the active rack.
    *
    * @param aProfiles Saved printers and active index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void initializeProfiles(const PrinterProfiles &aProfiles);

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the printer collection and its active index.
    *
    * @details Callers stage profile edits on a copy before committing through the undo stack.
    *
    * @param None.
    *
    * @return Printer profiles and active selection.
    */
   //------------------------------------------------------------------------------
   const PrinterProfiles &profiles() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Record palette and printer changes as one undo step.
    *
    * @details The profile owns both visible and inactive spools. Only visible ones enter the
    *    destination palette.
    *
    * @param aSource Editable source colors.
    * @param aProfiles Saved printers and active index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void configureProfiles(const Palette &aSource, const PrinterProfiles &aProfiles);

   //------------------------------------------------------------------------------
   /**
    * @brief Update the editable source colors and physical rack.
    *
    * @details Changing rack capacity can invalidate recipes that refer to removed slots.
    *
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void configure(const Palette &aSource, const Palette &aRack);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the working palette, which may differ from the author's colors.
    *
    * @details These are the working swatches. The file palette is preserved separately for
    *    restoration.
    *
    * @param None.
    *
    * @return Editable colors keyed by source ID.
    */
   //------------------------------------------------------------------------------
   const Palette &sourceColors() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect recipes in the order used by the destination controls.
    *
    * @details The array order determines destination numbers above the physical rack.
    *
    * @param None.
    *
    * @return Current virtual tool recipes in destination order.
    */
   //------------------------------------------------------------------------------
   const QJsonArray &mixes() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Install the initial recipes without recording an edit.
    *
    * @details Opening a document supplies the initial recipe list outside user edit history.
    *
    * @param aMixes Ordered virtual tool recipes.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void initializeMixes(const QJsonArray &aMixes);

   //------------------------------------------------------------------------------
   /**
    * @brief Compute the baseline assignments used when opening or resetting a project.
    *
    * @details Keep compatible source identities when they already correspond to available slots.
    *
    * @param aProject Project being processed.
    * @param aSources Source palette.
    * @param aRack Physical slot colors.
    * @param aMixes Ordered virtual tool recipes.
    * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
    *
    * @return Opening assignments for this project and rack.
    */
   //------------------------------------------------------------------------------
   static Mapping initialMapping(const Project &aProject, const Palette &aSources, const Palette &aRack,
                                 const QJsonArray &aMixes, const OpticalWeights &aWeights = OpticalWeights());

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the current rack's optical correction factors.
    *
    * @details The result depends on the current optical preferences and the loaded materials.
    *
    * @param None.
    *
    * @return Slot multipliers, or an empty map when optical correction is disabled.
    */
   //------------------------------------------------------------------------------
   OpticalWeights optics() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Select the project's optical inputs and enable or bypass their contribution.
    *
    * @details Keep the input measurements available when preview corrections are switched off.
    *
    * @param aInput Optical hints from the current project.
    * @param aEnabled True to enable optical correction.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setOptics(const FilamentOptics &aInput, bool aEnabled = true);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore opening colors and assignments as one undoable edit.
    *
    * @details Reset the mapping as one action so the user can restore intervening edits.
    *
    * @param aProject Project being processed.
    *
    * @return True if the reset changed the document and added an undo command.
    */
   //------------------------------------------------------------------------------
   bool resetMapping(const Project &aProject);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the current policy for creating virtual destinations.
    *
    * @details The selected policy controls when matching may add a recipe.
    *
    * @param None.
    *
    * @return Policy used to generate virtual destinations.
    */
   //------------------------------------------------------------------------------
   ColorMix::Mode matchMode() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore opening colors and rematch in one undo step.
    *
    * @details Compute the replacement before touching history so a rejected match leaves the current
    *    document intact.
    *
    * @param aProject Project being processed.
    * @param aMode Virtual color policy.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void resetAndMatch(const Project &aProject, ColorMix::Mode aMode);

   //------------------------------------------------------------------------------
   /**
    * @brief Compute new destinations using the active color policy.
    *
    * @details The current source palette may include user corrections to missing author colors.
    *
    * @param aProject Project being processed.
    * @param aSource Editable source colors.
    * @param aMode Virtual color policy.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void autoMatch(const Project &aProject, const Palette &aSource, ColorMix::Mode aMode);

   //------------------------------------------------------------------------------
   /**
    * @brief Record the revised virtual tools and dependent assignments together.
    *
    * @details A virtual entry can affect several destinations and must be updated as one
    *    configuration.
    *
    * @param aMixes Ordered virtual tool recipes.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void changeMixes(const QJsonArray &aMixes);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the physical rack without appending virtual colors.
    *
    * @details The active rack excludes virtual destinations and hidden slots.
    *
    * @param None.
    *
    * @return Loaded printer colors.
    */
   //------------------------------------------------------------------------------
   const Palette &printerColors() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore available file colors while preserving entries without author data.
    *
    * @details Entries absent from the author's palette retain their current working value.
    *
    * @param aFileColors Original file palette.
    *
    * @return Number of source colors restored from the file.
    */
   //------------------------------------------------------------------------------
   int restoreAuthorColors(const Palette &aFileColors);

   //------------------------------------------------------------------------------
   /**
    * @brief Record a single swatch edit in the undo history.
    *
    * @details Skip an unchanged swatch so it does not consume an undo step.
    *
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void changeColor(int aTool, bool aPrinter, const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Return the camera to its initial orientation and scale.
    *
    * @details Discard user pan and zoom so the whole model can be framed again.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void resetView();

   //------------------------------------------------------------------------------
   /**
    * @brief Choose whether a left drag pans or orbits the camera.
    *
    * @details The drag gesture changes meaning while both panes retain the same viewpoint.
    *
    * @param aEnabled Whether to enable this mode.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setPanMode(bool aEnabled);

   //------------------------------------------------------------------------------
   /**
    * @brief Increase magnification in both panes.
    *
    * @details Use the same zoom path as wheel input.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void zoomIn();

   //------------------------------------------------------------------------------
   /**
    * @brief Identify which renderer produced the current picking buffer.
    *
    * @details The selected backend can fall back when device setup or readback fails.
    *
    * @param None.
    *
    * @return True if the current visibility buffer was rendered on the GPU.
    */
   //------------------------------------------------------------------------------
   bool usingGpu() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Limit the next selection to a connected part.
    *
    * @details Changing the edit scope invalidates a part selection that no longer applies.
    *
    * @param aEnabled Whether to enable this mode.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setPartMode(bool aEnabled);

   //------------------------------------------------------------------------------
   /**
    * @brief Check whether a picked face anchors a local selection.
    *
    * @details The seed face anchors a local edit to a connected component.
    *
    * @param None.
    *
    * @return True if a connected part is selected.
    */
   //------------------------------------------------------------------------------
   bool hasPart() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Override the destination of the selected component.
    *
    * @details Translate the selected face set to persistent paint leaves before constructing the
    *    command.
    *
    * @param aTarget Destination tool ID.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void assignPart(int aTarget);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore whole-tool assignments for all edited components.
    *
    * @details Removing local overrides reveals the underlying whole-tool mapping.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void clearParts();

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect whole-tool assignments before per-leaf overrides.
    *
    * @details Part overrides remain separate from these whole-source defaults.
    *
    * @param None.
    *
    * @return Current destination for each source tool.
    */
   //------------------------------------------------------------------------------
   const Mapping &mapping() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Record a replacement assignment table as one undo step.
    *
    * @details Compare the proposed mapping with the current one before pushing a command.
    *
    * @param aNew Revised assignment table.
    * @param aDescription Undo history label.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void changeMapping(const Mapping &aNew, const QString &aDescription);

   //------------------------------------------------------------------------------
   /**
    * @brief Access the common undo stack used by both previews.
    *
    * @details Color, profile and mapping changes share one chronological command stack.
    *
    * @param None.
    *
    * @return Undo stack shared by palette, profile and assignment edits.
    */
   //------------------------------------------------------------------------------
   QUndoStack &history();

   //------------------------------------------------------------------------------
   /**
    * @brief Translate a widget position into the visible scene face.
    *
    * @details The background identifier is reserved. Convert the packed visible identifier back to a
    *    zero-based face index.
    *
    * @param aPosition Position in widget coordinates.
    * @param aRight True to sample the mapped pane, false for the original pane.
    *
    * @return Zero-based face index, or -1 for background or a frame awaiting a full-resolution render.
    */
   //------------------------------------------------------------------------------
   int visibleFace(const QPoint &aPosition, bool aRight) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve a face through its local edit first and its source mapping second.
    *
    * @details A local leaf override takes precedence over the source tool's default destination.
    *
    * @param aFace Zero-based index into the current scene's faces.
    *
    * @return Effective tool for the face after applying local overrides.
    */
   //------------------------------------------------------------------------------
   int destination(int aFace) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the assignment at the selected seed face.
    *
    * @details The effective tool includes any override on the selected leaf.
    *
    * @param None.
    *
    * @return Effective destination of the seed face, or zero without a selection.
    */
   //------------------------------------------------------------------------------
   int partTarget() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the overrides that will be applied during archive traversal.
    *
    * @details The keys are persistent paint leaf IDs rather than viewport coordinates.
    *
    * @param None.
    *
    * @return Paint leaf overrides keyed by leaf ID.
    */
   //------------------------------------------------------------------------------
   const PartEdits &edits() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Collect the destinations linked to a source for highlighting.
    *
    * @details Collect all affected destinations so the mapped pane highlights the correct pieces.
    *
    * @param aSource Source tool ID.
    *
    * @return Destinations used by the source, including local overrides.
    */
   //------------------------------------------------------------------------------
   QSet<int> targetsFor(int aSource) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Highlight the corresponding geometry in both panes.
    *
    * @details The selected number belongs to the pane that supplied the pick.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void selectTool(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the selection in the tool numbering of the active pane.
    *
    * @details The selection number must be interpreted together with the selection side.
    *
    * @param None.
    *
    * @return Highlighted tool number.
    */
   //------------------------------------------------------------------------------
   int selectedTool() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Identify which palette owns the current selection.
    *
    * @details The printer side uses destination IDs which may include virtual tools.
    *
    * @param None.
    *
    * @return True if the selection refers to the destination rack.
    */
   //------------------------------------------------------------------------------
   bool printerSelection() const;

signals:
   /// Report the stable axis selected from the reference view.
   void appearanceAxisChanged(int aAxis);

   //------------------------------------------------------------------------------
   /**
    * @brief Emitted once per scene after drawing both panes, including warning text.
    *
    * @details The progress display waits for both panes before announcing a completed load.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void previewsPainted();

   //------------------------------------------------------------------------------
   /**
    * @brief Notify controls that the printer configuration changed.
    *
    * @details Observers rebuild the rack and profile controls from the restored configuration.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void configurationChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Notify both panels of a single palette edit.
    *
    * @details The palette side disambiguates identical tool numbers in the two panes.
    *
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void swatchChanged(int aTool, bool aPrinter, const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Notify assignment controls after the mapping changes.
    *
    * @details Receivers can refresh affected destination rows after the command has taken effect.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void mappingChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Notify the window after local overrides change.
    *
    * @details Local changes can affect the review summary even if all source defaults stayed the same.
    *
    * @param aHasEdits Whether local overrides remain.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void partEditsChanged(bool aHasEdits);

   //------------------------------------------------------------------------------
   /**
    * @brief Report the highlighted tool and its palette.
    *
    * @details Receivers highlight the corresponding rows in both palettes.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void toolSelected(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Notify the user when linked geometry prevents an isolated edit.
    *
    * @details Multiple visible instances can refer to the same underlying paint leaves.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void sharedMesh();

   //------------------------------------------------------------------------------
   /**
    * @brief Arm a source assignment after picking the original model.
    *
    * @details A click in the source pane can begin an assignment to the next chosen spool.
    *
    * @param aSource Source tool ID.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void originalPicked(int aSource);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visible area requested by Qt.
    *
    * @details Update geometry and color caches before composing the panes and selection overlays.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void paintEvent(QPaintEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Remember the start of a pick or camera drag.
    *
    * @details Remember the press location so a short click can be distinguished from a drag.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void mousePressEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Pan or orbit both views once the drag threshold is exceeded.
    *
    * @details Apply camera movement to both panes so the user can compare the same surface.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void mouseMoveEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Complete a click selection or finish the drag.
    *
    * @details Only a completed click should initiate a pick after camera interaction.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void mouseReleaseEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Clear highlighting and restore the camera.
    *
    * @details A double click provides a way back to the fitted view.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void mouseDoubleClickEvent(QMouseEvent *) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Handle wheel input without changing tool assignments.
    *
    * @details Use the wheel delta to adjust the shared magnification.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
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
    *
    * @details After interaction stops, regenerate the settled image used for precise picking.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void settle();

   //------------------------------------------------------------------------------
   /**
    * @brief Compute visibility and shading shared by both previews.
    *
    * @details The visibility pass can be reused for palette edits because it stores face IDs and shade
    *    rather than final RGB.
    *
    * @param aSize Render target size in pixels.
    * @param aScale Projection scale.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void render(QSize aSize, float aScale = 2);

   //------------------------------------------------------------------------------
   /**
    * @brief Color and emphasis information used to shade one face.
    *
    * @details This small record keeps the information needed by the inner color loop independent of
    *    any widget.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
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
    *
    * @details Use the common visibility buffer for both images. Only the mapped side needs the layer
    *    sampler.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void recolor();

   //------------------------------------------------------------------------------
   /**
    * @brief Test the selection outline separately from deposited layer colors.
    *
    * @details A neighboring selection change identifies an outline even when adjacent faces share a
    *    color.
    *
    * @param aIndex Linear pixel position.
    * @param aWidth Render width.
    *
    * @return True if a selected sample touches the edge of the selection.
    */
   //------------------------------------------------------------------------------
   bool selectionEdge(int aIndex, int aWidth) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Select the frontmost surface at the click location.
    *
    * @details The pane establishes which palette owns the selected tool. Keep the original face as the
    *    anchor for a local edit.
    *
    * @param aPosition Position in widget coordinates.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void pick(const QPoint &aPosition);

   //------------------------------------------------------------------------------
   /**
    * @brief Check whether an inherited or unresolved tool needs a preview notice.
    *
    * @details Unresolved tools must remain distinguishable from a deliberately chosen dark swatch.
    *
    * @param None.
    *
    * @return True if the preview contains unresolved colors.
    */
   //------------------------------------------------------------------------------
   bool hasUnknown() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Locate a model viewport within the comparison widget.
    *
    * @details The two rectangles account for the gap between the views.
    *
    * @param aPane Preview pane index.
    *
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
    * @details The orientation indicator follows the same rotation as the shared model.
    *
    * @param aP Painter for the preview.
    * @param aCenter Projection center.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void drawAxes(QPainter &aP, QPoint aCenter) const;
   QImage mBackdrop;
   bool mPanMode = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Scale both views while preserving the pan offset.
    *
    * @details Keep zoom within the supported camera range and schedule a redraw.
    *
    * @param aSteps Number of wheel increments.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void zoomBy(double aSteps);
   QPoint mPress;
   Scene mScene;
   PrinterProfiles mProfiles;
   Palette mSource, mRack;
   LayerCamera mLayerCamera;
   LayerPreview mLayers;
   // Keep the reference visibility buffer across camera and palette changes.
   QVector<quint32> mReference;
   LayerCamera mReferenceCamera;
   bool mAutomatic = false, mScoreDirty = true;
   int mPreferredAxis = 2;
   void buildReference();
   double axisError(int aAxis, const OpticalWeights &aWeights, const QVector<QRgb> &aTable) const;
   void chooseAxis(const OpticalWeights &aWeights, const QVector<QRgb> &aTable);
   FilamentOptics mOptics;

   //------------------------------------------------------------------------------
   /**
    * @brief Calculate visual weights at the independent preview height.
    *
    * @details Use the display thickness when computing visibility for the layer simulation.
    *
    * @param None.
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
    * @details Separate the initial display palette from any later swatch edits.
    *
    * @param aProject Project being processed.
    *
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
    *
    * @details A single source may contribute to several output tools after local edits.
    *
    * @param None.
    *
    * @return None.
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
    * @details Build separate lookup tables for each pane and emphasis state outside the pixel loop.
    *
    * @param aLut Output tables indexed by pane and dimming state, then by color and shade.
    * @param aTargets Physical and virtual destination colors.
    * @param aPalette Compact source palette with entry zero reserved for unknown colors.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void buildShades(QVector<QRgb> (&aLut)[2][2], const Palette &aTargets, const QVector<QColor> &aPalette);

   //------------------------------------------------------------------------------
   /**
    * @brief Reuse the floor grid until the pane dimensions change.
    *
    * @details The floor grid depends on the viewport dimensions rather than the current palette.
    *
    * @param aWidth Width of one pane in logical pixels.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void prepareBackdrop(int aWidth);

   //------------------------------------------------------------------------------
   /**
    * @brief Draw the border, orientation cues and title for one pane.
    *
    * @details The pane title and border provide context even when no geometry is visible.
    *
    * @param aPainter Active painter for the comparison widget.
    * @param aPane Zero for the original pane or one for the mapped pane.
    * @param aX Left edge of the pane in logical pixels.
    * @param aWidth Width of one pane in logical pixels.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void drawFrame(QPainter &aPainter, int aPane, int aX, int aWidth);

   //------------------------------------------------------------------------------
   /**
    * @brief Label the selection, accounting for part overrides and multiple destinations.
    *
    * @details A selection can refer to multiple mapped tools when individual parts have overrides.
    *
    * @param aPainter Active painter for the comparison widget.
    * @param aPane Zero for the original pane or one for the mapped pane.
    * @param aX Left edge of the pane in logical pixels.
    * @param aWidth Width of one pane in logical pixels.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void drawSelection(QPainter &aPainter, int aPane, int aX, int aWidth);
};
} // namespace ColorMapper

#endif // COLORMAPPER_COMPARISON_HPP

// UNCLASSIFIED

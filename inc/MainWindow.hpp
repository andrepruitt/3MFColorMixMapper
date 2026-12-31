// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindow.hpp
 * @brief Declare the interface to coordinate the printer, mapping and review steps.
 * @date 2026-12-25
 *
 * @details The window presents one project throughout the workflow. Comparison owns the editable state
 *    and ProjectWorker handles lengthy file operations.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_MAINWINDOW_HPP
#define COLORMAPPER_MAINWINDOW_HPP

#include "ToolSlot.hpp"
#include "ProjectWorker.hpp"
#include "MixDialog.hpp"
#include "TargetPicker.hpp"
#include "PrinterButton.hpp"
#include "ProfileTransfer.hpp"
#include <QCheckBox>
#include "ColorSetup.hpp"
#include "Studio.hpp"
#include "Comparison.hpp"
#include "Project.hpp"
#include <QApplication>
#include <QCloseEvent>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHBoxLayout>
#include <QIcon>
#include "PlatePicker.hpp"
#include <QMenu>
#include <QMenuBar>
#include <QFormLayout>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QAction>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QTemporaryDir>
#include <QHeaderView>
#include <QTableWidget>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <stdexcept>
#include <utility>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Coordinate the printer, mapping and review steps.
 *
 * @details The window presents one project throughout the workflow. Comparison owns the editable state
 *    and ProjectWorker handles lengthy file operations.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class MainWindow : public QWidget
{
   friend class WindowTests;
   Q_OBJECT
   enum class Stage
   {
      Printer,
      Mapping,
      Review
   };
   Stage mStage = Stage::Printer;
   QPushButton *mPrinterStep = nullptr;
   QPushButton *mMappingStep = nullptr;
   QPushButton *mReviewStep = nullptr;
   QPushButton *mNext = nullptr;
   QPushButton *mOpen = nullptr;
   QWidget *mProfilesPanel = nullptr;
   QWidget *mMappingPanel = nullptr;
   QWidget *mRackPanel = nullptr;
   QWidget *mScope = nullptr;
   QComboBox *mRenderMode = nullptr;
   QDoubleSpinBox *mLayerHeight = nullptr;
   QComboBox *mBuildAxis = nullptr;
   QLabel *mAxisNote = nullptr;
   double mDisplayHeight = LayerPreview::DefaultHeight;
   double mSimulationHeight = .15;
   bool mSimulating = false;
   void showAppearanceAxis(int aAxis);

   //------------------------------------------------------------------------------
   /**
    * @brief Create mapped preview controls shared by mapping and review.
    *
    * @details The same controls are reused when the user changes from mapping to review.
    *
    * @param None.
    *
    * @return Toolbar containing appearance, layer height and build axis controls.
    */
   //------------------------------------------------------------------------------
   QWidget *layerControls();

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh only the preview when display parameters change.
    *
    * @details The original pane continues to use the file palette when layer parameters change.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void updateLayers();
   QWidget *mReviewPanel = nullptr;
   QLabel *mSummary = nullptr;
   QLabel *mChecks = nullptr;
   QTableWidget *mAssignments = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Build the stage selector and connect it to the shared document.
    *
    * @details The stage controls change the inspector without replacing the loaded project.
    *
    * @param aLayout Main window layout.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void buildSteps(QVBoxLayout *aLayout);

   //------------------------------------------------------------------------------
   /**
    * @brief Add the export summary and persistent action bar.
    *
    * @details Build the summary area separately from the editable source list.
    *
    * @param aPanel Inspector layout.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void buildReview(QVBoxLayout *aPanel);

   //------------------------------------------------------------------------------
   /**
    * @brief Change the inspector without replacing the document, camera or history.
    *
    * @details Coordinate navigation, panel visibility and the meaning of tool clicks.
    *
    * @param aStage Requested workflow stage.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setStage(Stage aStage);

   //------------------------------------------------------------------------------
   /**
    * @brief Follow the active navigation button or the primary action.
    *
    * @details Resolve the requested step against the currently available document.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void navigate();

   //------------------------------------------------------------------------------
   /**
    * @brief Update the review table and export checks from the live preview state.
    *
    * @details Count unique destinations independently from the number of source entries.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void refreshReview();

   //------------------------------------------------------------------------------
   /**
    * @brief Review a complete mapping or focus the first incomplete row.
    *
    * @details A missing assignment should direct the user back to its editable row.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void reviewProject();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize MainWindow for editing 3MF projects.
    *
    * @details Create and connect the shared controls before restoring layout and entering the first
    *    step.
    *
    * @param aParent Owning Qt widget.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   explicit MainWindow(QWidget *aParent = nullptr);

private:
   //------------------------------------------------------------------------------
   /**
    * @brief Restore the window before its first show.
    *
    * @details Qt adjusts the geometry for the available screens and scales the pane sizes to fit. Qt
    *    can adapt a saved frame to the screens currently connected.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void restoreWindowLayout();

   //------------------------------------------------------------------------------
   /**
    * @brief Save the last two-pane layout even when closing in enlarged mode.
    *
    * @details Avoid replacing a useful two-pane divider position with the temporary expanded state.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void saveWindowLayout();

   //------------------------------------------------------------------------------
   /**
    * @brief Seed the color picker with filament swatches.
    *
    * @details The custom chooser colors are starting suggestions independent of the current rack.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void populatePrusamentCustomColors();

   //------------------------------------------------------------------------------
   /**
    * @brief Create a control for opening a palette editor.
    *
    * @details The caller connects the button to the appropriate palette editor.
    *
    * @param None.
    *
    * @return Button for opening the corresponding swatch editor.
    */
   //------------------------------------------------------------------------------
   static QPushButton *editButton();

   QLabel *mCount = nullptr;
   QLabel *mLink = nullptr;
   QFrame *mNav = nullptr;
   int mToolCount = 8;
   QScrollArea *mRackScroll = nullptr;

   QComboBox *mWipeTower = nullptr;
   QComboBox *mProfile = nullptr;
   Palette mDefaultColors;
   QAction *mCreateProfile = nullptr;
   QAction *mRenameProfile = nullptr;
   QAction *mDuplicateProfile = nullptr;
   QAction *mDeleteProfile = nullptr;
   QAction *mExportCurrent = nullptr;
   QAction *mExportAll = nullptr;
   QAction *mImportProfiles = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Show the application version, purpose and developer.
    *
    * @details The displayed build version comes from the application metadata supplied by CMake.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showAbout();
#ifdef MAPPER_STORE
   void openReviewSample();
#endif

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild from the authoritative state after edits, undo and redo.
    *
    * @details Block selection signals while reconstructing the list and the active tower option.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void syncProfileList();

   //------------------------------------------------------------------------------
   /**
    * @brief Import or export profiles chosen from the profile menu.
    *
    * @details Keep imported records in a draft until the user accepts the merge summary.
    *
    * @param aAction Menu command selected by the user.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void transferProfiles(QAction *aAction);

   //------------------------------------------------------------------------------
   /**
    * @brief Stage the entire change until all prompts have been accepted.
    *
    * @details Only the selected action determines which record is edited or exported.
    *
    * @param aAction Menu command selected by the user.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void manageProfile(QAction *aAction);

   //------------------------------------------------------------------------------
   /**
    * @brief Activate the requested printer after checking affected assignments.
    *
    * @details Reusing the active index should not create an undo command.
    *
    * @param aIndex Zero-based selection index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void switchProfile(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Change only the active profile and keep the change in the undo history.
    *
    * @details Store the choice on the selected printer so switching profiles cannot transfer a tower
    *    override.
    *
    * @param aIndex Index of the chosen wipe tower policy.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setWipeTower(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Use the same loss checks for new profiles, deletions and ordinary switches.
    *
    * @details An incompatible rack can invalidate assignments and recipes. Confirm those consequences
    *    before committing.
    *
    * @param aProfiles Saved printers and active index.
    * @param aDelete Name of the profile being removed.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void applyProfileChange(const PrinterProfiles &aProfiles, const QString &aDelete = QString());

   //------------------------------------------------------------------------------
   /**
    * @brief Show the scope before a spool click can make an edit.
    *
    * @details Selection scope determines what the next click on a spool will change.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void updatePrompt();

   //------------------------------------------------------------------------------
   /**
    * @brief Edit filament information for the active printer and apply an accepted draft.
    *
    * @details The accepted material record is part of the active profile and participates in
    *    configuration history.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editFilaments();
   QAction *mOpticalMode = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh swatches and both views without remapping manual assignments.
    *
    * @details A changed optical estimate should not silently move a manual assignment.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void changeOptics();

   QAction *mAuthorColors = nullptr;
   QAction *mFileColors = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the original file without changing the editable source or printer palettes.
    *
    * @details Display file colors separately from any provisional or user-supplied corrections.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showFileColors();
   int mKnownColors = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief The file palette is immutable.
    *
    * @details A restored plate draft can differ from it. Apply known author colors without overwriting
    *    unknown source entries.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void restoreAuthorColors();

   QPushButton *mMixButton = nullptr;
   QScrollArea *mMixStrip = nullptr;
   QList<QPushButton *> mMixButtons;

   //------------------------------------------------------------------------------
   /**
    * @brief Open the recipe editor and commit accepted changes.
    *
    * @details Changing a recipe can affect every part using its virtual ID.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editMixes();

   //------------------------------------------------------------------------------
   /**
    * @brief Describe an imported recipe in the author's tool numbering.
    *
    * @details Source blends refer to the author's physical tool numbers.
    *
    * @param aTool One-based tool ID.
    *
    * @return Source blend description or an empty string for physical tools.
    */
   //------------------------------------------------------------------------------
   QString originalMixTip(int aTool) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild virtual tool buttons for the current recipes.
    *
    * @details The virtual buttons follow the physical rack in destination order.
    *
    * @param aColors Palette indexed by tool ID.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void refreshMixButtons(const Palette &aColors);

   PrinterButton *mTarget = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the printer identity supplied by the loaded project.
    *
    * @details The source can identify a machine without naming an exact nozzle preset.
    *
    * @param None.
    *
    * @return Printer identity recorded by the source project.
    */
   //------------------------------------------------------------------------------
   QString originalPrinter() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the printer preset represented by the main window.
    *
    * @details An explicit profile target takes priority over a preset inferred from file metadata.
    *
    * @param None.
    *
    * @return Printer preset currently shown on the main screen.
    */
   //------------------------------------------------------------------------------
   QString displayedPreset() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Update the model image and nozzle label.
    *
    * @details The button distinguishes an inherited file printer from an explicit target.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void refreshPrinterTarget();

   //------------------------------------------------------------------------------
   /**
    * @brief Prompt for a printer model and nozzle size.
    *
    * @details A different slot count can require a separate rack to preserve the previous printer.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void chooseTarget();

   //------------------------------------------------------------------------------
   /**
    * @brief Edit source and printer palettes as a single operation.
    *
    * @details Validate profile compatibility before installing edited colors and tools.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editSetup();

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the dropdown without triggering another match during undo or redo.
    *
    * @details Block the mode signal while restoring the selected policy from history.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void syncMatchMode();

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh the window after a profile or palette change.
    *
    * @details Refresh the active profile, tool visibility and destination controls together.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void syncSetup();

   //------------------------------------------------------------------------------
   /**
    * @brief Intercept child events that require coordination with the main window.
    *
    * @details Wheel focus, picking and preview overlays share this filter but require different event
    *    handling.
    *
    * @param aObject Watched child object.
    * @param aEvent Qt event being processed.
    *
    * @return True when the window handled the child event.
    */
   //------------------------------------------------------------------------------
   bool eventFilter(QObject *aObject, QEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize the tool icon, label and color description.
    *
    * @details The swatch and the selection indicator describe independent properties of the row.
    *
    * @param aSlot Tool row to update.
    * @param aPrinter True for the printer side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void updateButtonAppearance(ToolSlot &aSlot, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Build rows only for referenced tools.
    *
    * @details A separate scrollbar keeps the printer buttons available while scrolling a long list of
    *    sources. Preserve source IDs even if the original file skipped some tool numbers.
    *
    * @param aUsedToolNumbers Referenced source IDs.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setVisibleSourceTools(const QSet<int> &aUsedToolNumbers);

   //------------------------------------------------------------------------------
   /**
    * @brief Persist the active printer and loaded colors.
    *
    * @details Store the complete collection so inactive printers retain their own nozzle and tower
    *    policy.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void savePrinterRack();

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild available destinations for every source row.
    *
    * @details Use destination IDs from item data so a label change cannot alter a mapping.
    *
    * @param aResetToIdentity Whether to restore the initial mapping.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void refreshTargetDropdowns(bool aResetToIdentity = false);

   //------------------------------------------------------------------------------
   /**
    * @brief Apply a color edit, undo or redo to the controls and persistent spool rack.
    *    refreshTargetDropdowns blocks combo signals and preserves the tool numbers.
    *
    * @details Reflect the current palette entry without writing a second history command.
    *
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void syncSwatch(int aTool, bool aPrinter, const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Edit one color without changing its tool ID.
    *
    * @details Use the selected palette side to identify the correct tool before opening the chooser.
    *
    * @param aIndex Zero-based selection index.
    * @param aPrinter True for the printer side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editSwatch(int aIndex, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Open the clicked printer slot in the color chooser.
    *
    * @details Physical tool colors belong to the current profile.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editPrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Open the clicked source swatch in the color chooser.
    *
    * @details A source edit changes the working palette and leaves the original available for
    *    restoration.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editSource();

   QAction *mClear = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Keep tool selection separate from editing the adjacent swatch.
    *
    * @details The same number can identify a source and a printer tool, so the side is significant.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    *
    * @return Selectable tool control.
    */
   //------------------------------------------------------------------------------
   QPushButton *toolButton(int aNumber, bool aPrinter);

   QLabel *mPrinterGroup = nullptr;
   int mPendingSource = 0;
   QPushButton *mPartOnly = nullptr;
   QAction *mResetParts = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Explain why a linked mesh cannot be changed independently.
    *
    * @details A leaf shared by several instances affects every occurrence of that stored mesh.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void linkedPart();

   //------------------------------------------------------------------------------
   /**
    * @brief Clear any pending click and show the full preview after a history step.
    *
    * @details The part being restored may differ from the current selection. The command restores the
    *    corresponding controls through the comparison signals.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void undoEdit();

   //------------------------------------------------------------------------------
   /**
    * @brief Reapply the next command and clear the pending selection.
    *
    * @details Replay the saved action without repeating the original color search.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void redoEdit();

   //------------------------------------------------------------------------------
   /**
    * @brief Clear local overrides while preserving whole-tool assignments.
    *
    * @details Keep whole-tool assignments while removing local overrides.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void resetParts();

   //------------------------------------------------------------------------------
   /**
    * @brief Arm one spool assignment from Original or a whole-tool row.
    *
    * @details Remember which source a subsequent printer click should affect.
    *
    * @param aSource Source tool ID.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void beginAssignment(int aSource);

   //------------------------------------------------------------------------------
   /**
    * @brief Disarm the pending source click.
    *
    * @details Clear the pending source without editing any existing assignments.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void cancelAssignment();

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize tool selection after a model click.
    *
    * @details Interpret the picked number in the palette belonging to the selected pane.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void selectionPicked(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Interpret a tool button press using the current assignment scope.
    *
    * @details The current workflow step distinguishes color editing from mapping. Local scope
    *    additionally requires a selected part.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void chooseTool();

   //------------------------------------------------------------------------------
   /**
    * @brief Remove highlighting from the list and both previews.
    *
    * @details Clear both the visible highlight and any pending assignment.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void clearSelection();

   //------------------------------------------------------------------------------
   /**
    * @brief Link both sides without changing the keyboard selection.
    *
    * @details Emphasize the selected button without changing the color it represents.
    *
    * @param aButton Button to highlight.
    * @param aSelected Current selection.
    * @param aLinked Whether the tool is linked to the selection.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void markButton(QPushButton *aButton, bool aSelected, bool aLinked);

   //------------------------------------------------------------------------------
   /**
    * @brief Mark the chosen row and its linked printer slots.
    *
    * @details A single source can highlight multiple destinations after part edits.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showSelection(int aNumber, bool aPrinter);

   Comparison *mComparison = nullptr;
   QPushButton *mExpand = nullptr;
   QScrollArea *mTools = nullptr;
   QSplitter *mSplitter = nullptr;
   QList<int> mNormalSizes;

   //------------------------------------------------------------------------------
   /**
    * @brief Toggle the tool panel while retaining splitter sizes.
    *
    * @details Keep the normal splitter state available when returning from enlarged mode.
    *
    * @param aExpanded Whether to hide the side panel.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void expandPreview(bool aExpanded);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore all controls without recording a second command for each row.
    *
    * @details Block change notifications while mirroring assignments from history.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void syncDropdowns();

   //------------------------------------------------------------------------------
   /**
    * @brief Whole-tool clicks and dropdowns share the same history path.
    *
    * @details The comparison still holds the old value when currentIndexChanged fires. The source
    *    identity survives row reordering and palette changes.
    *
    * @param aSource Source tool ID.
    * @param aTarget Destination tool ID.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void mapSource(int aSource, int aTarget);

   //------------------------------------------------------------------------------
   /**
    * @brief Apply a dropdown destination to its source.
    *
    * @details Resolve the selected destination from item data rather than the label text.
    *
    * @param aIndex Zero-based selection index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void selectionChanged(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Initialize a project or refresh swatches without adding a history entry.
    *
    * @details Geometry can remain cached when only mapping and emphasis change.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void updatePreview();
   Project mProject;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the active physical slots in printer order.
    *
    * @details Read the active physical palette before adding any virtual destinations.
    *
    * @param None.
    *
    * @return Physical filament colors keyed by one-based slot number.
    */
   //------------------------------------------------------------------------------
   Palette rack() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore opening assignments and refresh the controls.
    *
    * @details Rebuild the baseline using the open project's assignments and the active rack.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void resetMapping();

   //------------------------------------------------------------------------------
   /**
    * @brief Reset and rematch after a change of policy.
    *
    * @details Changing the policy starts a fresh match and participates in undo history.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void matchModeChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Match the edited palette to the printer rack.
    *
    * @details Use the current policy while honoring edits to the source palette.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void autoMatchClosestColors();

   //------------------------------------------------------------------------------
   /**
    * @brief Execute the selected matching policy and report any conflicts.
    *
    * @details Keep matching errors separate from successful changes to the history stack.
    *
    * @param aReset Whether to restore the opening state first.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void runMatch(bool aReset);

   //------------------------------------------------------------------------------
   /**
    * @brief A saved folder may have been moved or its drive disconnected.
    *
    * @details Open and Save As have independent keys so browsing for an input does not move the export
    *    folder.
    *
    * @param aKey Settings key for this dialog.
    *
    * @return Most recent accessible folder.
    */
   //------------------------------------------------------------------------------
   QString dialogDirectory(const QString &aKey) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Update only the dialog whose operation completed successfully.
    *
    * @details Remember the containing folder rather than a specific filename.
    *
    * @param aKey Settings key for this dialog.
    * @param aFile Selected file path.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void rememberDirectory(const QString &aKey, const QString &aFile);

   //------------------------------------------------------------------------------
   /**
    * @brief Choose a 3MF archive and start loading it.
    *
    * @details Only an accepted input selection starts a file operation.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void browseInputFile();

   //------------------------------------------------------------------------------
   /**
    * @brief Check dropped URLs before starting a project load.
    *
    * @details Validate the dropped URL before starting the same load path used by the picker.
    *
    * @param aData Input data.
    *
    * @return Local 3MF path or an empty string for an unsupported drop.
    */
   //------------------------------------------------------------------------------
   static QString droppedProject(const QMimeData *aData);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Save the window layout before closing.
    *
    * @details Allow background work to stop before disposing of the window.
    *
    * @param aEvent Qt event being processed.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void closeEvent(QCloseEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Accept a supported project when the window is idle.
    *
    * @details Advertise acceptance only for a supported drop.
    *
    * @param aEvent Qt event being processed.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void dragEnterEvent(QDragEnterEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Open the dropped project.
    *
    * @details Pass the accepted local file through the ordinary project-opening path.
    *
    * @param aEvent Qt event being processed.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void dropEvent(QDropEvent *aEvent) override;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by MainWindow.
    *
    * @details The worker must stop before the widgets receiving its notifications are destroyed.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~MainWindow() override;

   //------------------------------------------------------------------------------
   /**
    * @brief Start reading a new project without blocking the GUI.
    *
    * @details Opening a new document clears any pending plate-switch identity check.
    *
    * @param aName Input archive path.
    * @param aFromDialog Whether to remember the chosen directory.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void openProject(const QString &aName, bool aFromDialog = false);

private:
   //------------------------------------------------------------------------------
   /**
    * @brief Editable state retained while another plate is open.
    *
    * @details A plate can be revisited without carrying assignments over to unrelated geometry from
    *    the same archive.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct PlateDraft
   {
      Palette mSources;
      Mapping mMap;
      PartEdits mEdits;
      QJsonArray mMixes;
      int mPhysical;
   };
   QMap<int, PlateDraft> mDrafts;
   QPushButton *mPlateButton = nullptr;
   bool mSwitchingPlate = false;
   QByteArray mExpectedDigest;

   //------------------------------------------------------------------------------
   /**
    * @brief List occupied plates and mark the current one.
    *
    * @details Menu actions carry actual plate IDs even when numbering is sparse.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void populatePlateMenu();

   //------------------------------------------------------------------------------
   /**
    * @brief Request a single occupied plate from the open project.
    *
    * @details A chosen plate reuses the input path while replacing the visible scene.
    *
    * @param aProject Project being processed.
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void loadPlate(const Project &aProject, int aPlate);

   //------------------------------------------------------------------------------
   /**
    * @brief Switch plates while retaining the current draft.
    *
    * @details The outgoing edits must remain available if the user comes back to this plate.
    *
    * @param aAction Menu command selected by the user.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void switchPlate(QAction *aAction);

   //------------------------------------------------------------------------------
   /**
    * @brief Keep drafts only for this open archive.
    *
    * @details Never carry leaf IDs to a different file, even if its plate names or path happen to
    *    match. The stored digest prevents a draft being attached to a changed archive.
    *
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    * @param aDraft Staged changes.
    *
    * @return True if the plate draft can be restored.
    */
   //------------------------------------------------------------------------------
   bool prepareDraft(int aPlate, PlateDraft &aDraft);

   ProjectWorker mWorker;

   //------------------------------------------------------------------------------
   /**
    * @brief Confirm physical dimensions before publishing a new project.
    *
    * @details The GUI supplies one scale factor to the worker and must also wake it on cancellation.
    *
    * @param aExtent Referenced OBJ vertex bounds.
    * @param aDeclared Source unit from the file, if present.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void chooseObjSize(QVector3D aExtent, const QString &aDeclared);
   QWidget *mBody = nullptr;
   QProgressBar *mProgress = nullptr;
   QPushButton *mStop = nullptr;
   bool mBusy = false, mCanceled = false;
   bool mWaitingForPreview = false;
   bool mOpenedFromDialog = false;
   QString mFileName;
   QString mOutput;
   bool mSaving = false;
   QTimer mDismiss;

   //------------------------------------------------------------------------------
   /**
    * @brief Initialize progress and lock conflicting controls.
    *
    * @details Initialize the progress state before the worker can send its first update.
    *
    * @param aPath File path.
    * @param aSaving True for a save operation.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void startOperation(const QString &aPath, bool aSaving);

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize control availability with file activity.
    *
    * @details Disable conflicting actions while leaving the cancellation path available.
    *
    * @param aBusy Whether a file operation is running.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setBusy(bool aBusy);

   //------------------------------------------------------------------------------
   /**
    * @brief Display the latest worker stage and percentage.
    *
    * @details The final part of the load includes rendering the newly installed model.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showProgress(int aPercent, const QString &aStage);

   //------------------------------------------------------------------------------
   /**
    * @brief Request cancellation of the active file operation.
    *
    * @details Cancellation is cooperative and must also release a worker waiting for a dialog.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void cancelOperation();

   //------------------------------------------------------------------------------
   /**
    * @brief Handle completion on the GUI thread.
    *
    * @details A successful load remains busy until the first preview frame has been painted. A first
    *    pass can yield a plate inventory instead of a printable scene.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void finishOperation();

   //------------------------------------------------------------------------------
   /**
    * @brief Complete the load after the two panes have been drawn.
    *
    * @details The window can return to idle after the preview has painted both panes.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void finishPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Validate the assignments and prompt for a mapped output file.
    *
    * @details Validate assignments and resolve the active printer before copying the project into the
    *    save worker.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void processFile();
   QLineEdit *mInputPathEdit = nullptr;
   QLabel *mEmptyPlaceholderLabel = nullptr;
   QComboBox *mMatchMode = nullptr;
   QPushButton *mAutoMatchBtn = nullptr;
   QAction *mResetMapping = nullptr;
   QPushButton *mProcessBtn = nullptr;
   QLabel *mStatusLabel = nullptr;
   QScrollArea *mSourceScroll = nullptr;
   QHash<int, int> mSourceRows;
   QList<ToolSlot> mSourceTools;
   QList<ToolSlot> mPrinterTools;
   QSet<int> mActiveSourceTools;

   //------------------------------------------------------------------------------
   /**
    * @brief Validate a unique name and stage a create, rename or duplicate operation.
    *
    * @details Renaming preserves the existing rack. Duplication starts with a copy and creation starts
    *    with defaults.
    *
    * @param aProfiles Working copy of the printer collection.
    * @param aCurrent Active profile before editing.
    * @param aCreate True to start a new profile with default colors.
    * @param aRename True to rename in place. With both flags false the profile is duplicated.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editProfile(PrinterProfiles &aProfiles, const PrinterProfile &aCurrent, bool aCreate, bool aRename);

   //------------------------------------------------------------------------------
   /**
    * @brief Reveal the linked rows without changing their assignments.
    *
    * @details Reveal the relevant row even when the user selected a face outside the panel.
    *
    * @param aNumber One-based tool ID, or zero to clear the selection.
    * @param aPrinter True for the printer side, false for the source side.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void scrollToSelection(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Reconcile cancellation with the worker's final commit status.
    *
    * @details A completed commit takes priority over a cancellation that arrived afterward.
    *
    * @param aError Worker failure text, empty on success or cancellation.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void finishSave(const QString &aError);

   //------------------------------------------------------------------------------
   /**
    * @brief Transfer the completed project into the window and restore the plate draft.
    *
    * @details Restore the selected plate's working state only after the new scene is available.
    *
    * @param aLoaded Completed project moved into the window.
    * @param aDraft Saved mapping, palette and part overrides for the chosen plate.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void displayProject(Project &aLoaded, const PlateDraft &aDraft);
};
} // namespace ColorMapper

#endif // COLORMAPPER_MAINWINDOW_HPP

// UNCLASSIFIED

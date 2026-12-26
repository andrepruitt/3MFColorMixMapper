// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file MainWindow.hpp */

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

   //------------------------------------------------------------------------------
   /** @brief Create mapped preview controls shared by mapping and review. */
   //------------------------------------------------------------------------------
   QWidget *layerControls();

   //------------------------------------------------------------------------------
   /** @brief Refresh only the preview when display parameters change. */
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
    * @param aLayout Main window layout.
    */
   //------------------------------------------------------------------------------
   void buildSteps(QVBoxLayout *aLayout);

   //------------------------------------------------------------------------------
   /**
    * @brief Add the export summary and persistent action bar.
    *
    * @param aPanel Inspector layout.
    */
   //------------------------------------------------------------------------------
   void buildReview(QVBoxLayout *aPanel);

   //------------------------------------------------------------------------------
   /**
    * @brief Change the inspector without replacing the document, camera or history.
    *
    * @param aStage Requested workflow stage.
    */
   //------------------------------------------------------------------------------
   void setStage(Stage aStage);

   //------------------------------------------------------------------------------
   /**
    * @brief Follow the active navigation button or the primary action.
    */
   //------------------------------------------------------------------------------
   void navigate();

   //------------------------------------------------------------------------------
   /**
    * @brief Update the review table and export checks from the live preview state.
    */
   //------------------------------------------------------------------------------
   void refreshReview();

   //------------------------------------------------------------------------------
   /**
    * @brief Review a complete mapping or focus the first incomplete row.
    */
   //------------------------------------------------------------------------------
   void reviewProject();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize MainWindow for editing 3MF projects.
    *
    * @param aParent Owning Qt widget.
    */
   //------------------------------------------------------------------------------
   explicit MainWindow(QWidget *aParent = nullptr);

private:
   //------------------------------------------------------------------------------
   /**
    * @brief Restore the window before its first show. Qt adjusts the geometry for the available screens
    *    and scales the pane sizes to fit.
    */
   //------------------------------------------------------------------------------
   void restoreWindowLayout();

   //------------------------------------------------------------------------------
   /**
    * @brief Save the last two-pane layout even when closing in enlarged mode.
    */
   //------------------------------------------------------------------------------
   void saveWindowLayout();

   //------------------------------------------------------------------------------
   /**
    * @brief Seed the color picker with filament swatches.
    */
   //------------------------------------------------------------------------------
   static void populatePrusamentCustomColors();

   //------------------------------------------------------------------------------
   /**
    * @brief Create a control for opening a palette editor.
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
    */
   //------------------------------------------------------------------------------
   void showAbout();

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild from the authoritative state after edits, undo and redo.
    */
   //------------------------------------------------------------------------------
   void syncProfileList();

   //------------------------------------------------------------------------------
   /**
    * @brief Import or export profiles chosen from the profile menu.
    *
    * @param aAction Menu command selected by the user.
    */
   //------------------------------------------------------------------------------
   void transferProfiles(QAction *aAction);

   //------------------------------------------------------------------------------
   /**
    * @brief Stage the entire change until all prompts have been accepted.
    *
    * @param aAction Menu command selected by the user.
    */
   //------------------------------------------------------------------------------
   void manageProfile(QAction *aAction);

   //------------------------------------------------------------------------------
   /**
    * @brief Activate the requested printer after checking affected assignments.
    *
    * @param aIndex Zero-based selection index.
    */
   //------------------------------------------------------------------------------
   void switchProfile(int aIndex);
   void setWipeTower(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Use the same loss checks for new profiles, deletions and ordinary switches.
    *
    * @param aProfiles Saved printers and active index.
    * @param aDelete Name of the profile being removed.
    */
   //------------------------------------------------------------------------------
   void applyProfileChange(const PrinterProfiles &aProfiles, const QString &aDelete = QString());

   //------------------------------------------------------------------------------
   /**
    * @brief Show the scope before a spool click can make an edit.
    */
   //------------------------------------------------------------------------------
   void updatePrompt();

   //------------------------------------------------------------------------------
   /**
    * @brief Edit the current printer’s loaded spools as a single undoable change.
    */
   //------------------------------------------------------------------------------
   void editFilaments();
   QAction *mOpticalMode = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh swatches and both views without remapping manual assignments.
    */
   //------------------------------------------------------------------------------
   void changeOptics();

   QAction *mAuthorColors = nullptr;
   QAction *mFileColors = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the original file without changing the editable source or printer palettes.
    */
   //------------------------------------------------------------------------------
   void showFileColors();
   int mKnownColors = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief The file palette is immutable. A restored plate draft can differ from it.
    */
   //------------------------------------------------------------------------------
   void restoreAuthorColors();

   QPushButton *mMixButton = nullptr;
   QScrollArea *mMixStrip = nullptr;
   QList<QPushButton *> mMixButtons;

   //------------------------------------------------------------------------------
   /**
    * @brief Open the recipe editor and commit accepted changes.
    */
   //------------------------------------------------------------------------------
   void editMixes();

   //------------------------------------------------------------------------------
   /**
    * @brief Describe an imported recipe in the author's tool numbering.
    *
    * @param aTool One-based tool ID.
    * @return Source blend description or an empty string for physical tools.
    */
   //------------------------------------------------------------------------------
   QString originalMixTip(int aTool) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild virtual tool buttons for the current recipes.
    *
    * @param aColors Palette indexed by tool ID.
    */
   //------------------------------------------------------------------------------
   void refreshMixButtons(const Palette &aColors);

   PrinterButton *mTarget = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the printer identity supplied by the loaded project.
    *
    * @return Printer identity recorded by the source project.
    */
   //------------------------------------------------------------------------------
   QString originalPrinter() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the printer preset represented by the main window.
    *
    * @return Printer preset currently shown on the main screen.
    */
   //------------------------------------------------------------------------------
   QString displayedPreset() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Update the model image and nozzle label.
    */
   //------------------------------------------------------------------------------
   void refreshPrinterTarget();

   //------------------------------------------------------------------------------
   /**
    * @brief Prompt for a printer model and nozzle size.
    */
   //------------------------------------------------------------------------------
   void chooseTarget();

   //------------------------------------------------------------------------------
   /**
    * @brief Edit source and printer palettes as a single operation.
    */
   //------------------------------------------------------------------------------
   void editSetup();

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the dropdown without triggering another match during undo or redo.
    */
   //------------------------------------------------------------------------------
   void syncMatchMode();

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh the window after a profile or palette change.
    */
   //------------------------------------------------------------------------------
   void syncSetup();

   //------------------------------------------------------------------------------
   /**
    * @brief Intercept child events that require coordination with the main window.
    *
    * @param aObject Watched child object.
    * @param aEvent Qt event being processed.
    * @return True when the window handled the child event.
    */
   //------------------------------------------------------------------------------
   bool eventFilter(QObject *aObject, QEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize the tool icon, label and color description.
    *
    * @param aSlot Tool row to update.
    * @param aPrinter True for the printer side.
    */
   //------------------------------------------------------------------------------
   void updateButtonAppearance(ToolSlot &aSlot, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Build rows only for referenced tools. A separate scrollbar keeps the printer buttons
    *    available while scrolling a long list of sources.
    *
    * @param aUsedToolNumbers Referenced source IDs.
    */
   //------------------------------------------------------------------------------
   void setVisibleSourceTools(const QSet<int> &aUsedToolNumbers);

   //------------------------------------------------------------------------------
   /**
    * @brief Persist the active printer and loaded colors.
    */
   //------------------------------------------------------------------------------
   void savePrinterRack();

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild available destinations for every source row.
    *
    * @param aResetToIdentity Whether to restore the initial mapping.
    */
   //------------------------------------------------------------------------------
   void refreshTargetDropdowns(bool aResetToIdentity = false);

   //------------------------------------------------------------------------------
   /**
    * @brief Apply a color edit, undo or redo to the controls and persistent spool rack.
    *    refreshTargetDropdowns blocks combo signals and preserves the tool numbers.
    *
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    */
   //------------------------------------------------------------------------------
   void syncSwatch(int aTool, bool aPrinter, const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Edit one color without changing its tool ID.
    *
    * @param aIndex Zero-based selection index.
    * @param aPrinter True for the printer side.
    */
   //------------------------------------------------------------------------------
   void editSwatch(int aIndex, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Open the clicked printer slot in the color chooser.
    */
   //------------------------------------------------------------------------------
   void editPrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Open the clicked source swatch in the color chooser.
    */
   //------------------------------------------------------------------------------
   void editSource();

   QAction *mClear = nullptr;

   //------------------------------------------------------------------------------
   /**
    * @brief Keep tool selection separate from editing the adjacent swatch.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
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
    */
   //------------------------------------------------------------------------------
   void linkedPart();

   //------------------------------------------------------------------------------
   /**
    * @brief Clear any pending click and show the full preview after a history step. The part being
    *    restored may differ from the current selection.
    */
   //------------------------------------------------------------------------------
   void undoEdit();

   //------------------------------------------------------------------------------
   /**
    * @brief Reapply the next command and clear the pending selection.
    */
   //------------------------------------------------------------------------------
   void redoEdit();

   //------------------------------------------------------------------------------
   /**
    * @brief Clear local overrides while preserving whole-tool assignments.
    */
   //------------------------------------------------------------------------------
   void resetParts();

   //------------------------------------------------------------------------------
   /**
    * @brief Arm one spool assignment from Original or a whole-tool row.
    *
    * @param aSource Source tool ID.
    */
   //------------------------------------------------------------------------------
   void beginAssignment(int aSource);

   //------------------------------------------------------------------------------
   /**
    * @brief Disarm the pending source click.
    */
   //------------------------------------------------------------------------------
   void cancelAssignment();

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize tool selection after a model click.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   //------------------------------------------------------------------------------
   void selectionPicked(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Interpret a tool button press using the current assignment scope.
    */
   //------------------------------------------------------------------------------
   void chooseTool();

   //------------------------------------------------------------------------------
   /**
    * @brief Remove highlighting from the list and both previews.
    */
   //------------------------------------------------------------------------------
   void clearSelection();

   //------------------------------------------------------------------------------
   /**
    * @brief Link both sides without changing the keyboard selection.
    *
    * @param aButton Button to highlight.
    * @param aSelected Current selection.
    * @param aLinked Whether the tool is linked to the selection.
    */
   //------------------------------------------------------------------------------
   void markButton(QPushButton *aButton, bool aSelected, bool aLinked);

   //------------------------------------------------------------------------------
   /**
    * @brief Mark the chosen row and its linked printer slots.
    *
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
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
    * @param aExpanded Whether to hide the side panel.
    */
   //------------------------------------------------------------------------------
   void expandPreview(bool aExpanded);

   //------------------------------------------------------------------------------
   /**
    * @brief Restore all controls without recording a second command for each row.
    */
   //------------------------------------------------------------------------------
   void syncDropdowns();

   //------------------------------------------------------------------------------
   /**
    * @brief Whole-tool clicks and dropdowns share the same history path. The comparison still holds the
    *    old value when currentIndexChanged fires.
    *
    * @param aSource Source tool ID.
    * @param aTarget Destination tool ID.
    */
   //------------------------------------------------------------------------------
   void mapSource(int aSource, int aTarget);

   //------------------------------------------------------------------------------
   /**
    * @brief Apply a dropdown destination to its source.
    *
    * @param aIndex Zero-based selection index.
    */
   //------------------------------------------------------------------------------
   void selectionChanged(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Initialize a project or refresh swatches without adding a history entry.
    */
   //------------------------------------------------------------------------------
   void updatePreview();
   Project mProject;

   //------------------------------------------------------------------------------
   /**
    * @brief Read the active physical slots in printer order.
    *
    * @return Physical filament colors keyed by one-based slot number.
    */
   //------------------------------------------------------------------------------
   Palette rack() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Restore opening assignments and refresh the controls.
    */
   //------------------------------------------------------------------------------
   void resetMapping();

   //------------------------------------------------------------------------------
   /**
    * @brief Reset and rematch after a change of policy.
    */
   //------------------------------------------------------------------------------
   void matchModeChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Match the edited palette to the printer rack.
    */
   //------------------------------------------------------------------------------
   void autoMatchClosestColors();

   //------------------------------------------------------------------------------
   /**
    * @brief Execute the selected matching policy and report any conflicts.
    *
    * @param aReset Whether to restore the opening state first.
    */
   //------------------------------------------------------------------------------
   void runMatch(bool aReset);

   //------------------------------------------------------------------------------
   /**
    * @brief A saved folder may have been moved or its drive disconnected.
    *
    * @param aKey Settings key for this dialog.
    * @return Most recent accessible folder.
    */
   //------------------------------------------------------------------------------
   QString dialogDirectory(const QString &aKey) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Update only the dialog whose operation completed successfully.
    *
    * @param aKey Settings key for this dialog.
    * @param aFile Selected file path.
    */
   //------------------------------------------------------------------------------
   static void rememberDirectory(const QString &aKey, const QString &aFile);

   //------------------------------------------------------------------------------
   /**
    * @brief Choose a 3MF archive and start loading it.
    */
   //------------------------------------------------------------------------------
   void browseInputFile();

   //------------------------------------------------------------------------------
   /**
    * @brief Check dropped URLs before starting a project load.
    *
    * @param aData Input data.
    * @return Local 3MF path or an empty string for an unsupported drop.
    */
   //------------------------------------------------------------------------------
   static QString droppedProject(const QMimeData *aData);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Save the window layout before closing.
    *
    * @param aEvent Qt event being processed.
    */
   //------------------------------------------------------------------------------
   void closeEvent(QCloseEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Accept a supported project when the window is idle.
    *
    * @param aEvent Qt event being processed.
    */
   //------------------------------------------------------------------------------
   void dragEnterEvent(QDragEnterEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Open the dropped project.
    *
    * @param aEvent Qt event being processed.
    */
   //------------------------------------------------------------------------------
   void dropEvent(QDropEvent *aEvent) override;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Release resources owned by MainWindow.
    */
   //------------------------------------------------------------------------------
   ~MainWindow() override;

   //------------------------------------------------------------------------------
   /**
    * @brief Start reading a new project without blocking the GUI.
    *
    * @param aName Input archive path.
    * @param aFromDialog Whether to remember the chosen directory.
    */
   //------------------------------------------------------------------------------
   void openProject(const QString &aName, bool aFromDialog = false);

private:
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
    */
   //------------------------------------------------------------------------------
   void populatePlateMenu();

   //------------------------------------------------------------------------------
   /**
    * @brief Request a single occupied plate from the open project.
    *
    * @param aProject Project being processed.
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    */
   //------------------------------------------------------------------------------
   void loadPlate(const Project &aProject, int aPlate);

   //------------------------------------------------------------------------------
   /**
    * @brief Switch plates while retaining the current draft.
    *
    * @param aAction Menu command selected by the user.
    */
   //------------------------------------------------------------------------------
   void switchPlate(QAction *aAction);

   //------------------------------------------------------------------------------
   /**
    * @brief Keep drafts only for this open archive. Never carry leaf IDs to a different file, even if its
    *    plate names or path happen to match.
    *
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    * @param aDraft Staged changes.
    * @return True if the plate draft can be restored.
    */
   //------------------------------------------------------------------------------
   bool prepareDraft(int aPlate, PlateDraft &aDraft);

   ProjectWorker mWorker;

   //------------------------------------------------------------------------------
   /**
    * @brief Confirm physical dimensions before publishing a new project.
    *
    * @param aExtent Referenced OBJ vertex bounds.
    * @param aDeclared Source unit from the file, if present.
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
    * @param aPath File path.
    * @param aSaving True for a save operation.
    */
   //------------------------------------------------------------------------------
   void startOperation(const QString &aPath, bool aSaving);

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize control availability with file activity.
    *
    * @param aBusy Whether a file operation is running.
    */
   //------------------------------------------------------------------------------
   void setBusy(bool aBusy);

   //------------------------------------------------------------------------------
   /**
    * @brief Display the latest worker stage and percentage.
    *
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    */
   //------------------------------------------------------------------------------
   void showProgress(int aPercent, const QString &aStage);

   //------------------------------------------------------------------------------
   /**
    * @brief Request cancellation of the active file operation.
    */
   //------------------------------------------------------------------------------
   void cancelOperation();

   //------------------------------------------------------------------------------
   /**
    * @brief Handle completion on the GUI thread. A successful load remains busy until the first preview
    *    frame has been painted.
    */
   //------------------------------------------------------------------------------
   void finishOperation();

   //------------------------------------------------------------------------------
   /**
    * @brief Complete the load after the two panes have been drawn.
    */
   //------------------------------------------------------------------------------
   void finishPreview();

   //------------------------------------------------------------------------------
   /**
    * @brief Validate the assignments and prompt for a mapped output file.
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
    * @param aProfiles Working copy of the printer collection.
    * @param aCurrent Active profile before editing.
    * @param aCreate True to start a new profile with default colors.
    * @param aRename True to rename in place. With both flags false the profile is duplicated.
    */
   //------------------------------------------------------------------------------
   void editProfile(PrinterProfiles &aProfiles, const PrinterProfile &aCurrent, bool aCreate, bool aRename);

   //------------------------------------------------------------------------------
   /**
    * @brief Reveal the linked rows without changing their assignments.
    *
    * @param aNumber One-based tool ID, or zero to clear the selection.
    * @param aPrinter True for the printer side, false for the source side.
    */
   //------------------------------------------------------------------------------
   void scrollToSelection(int aNumber, bool aPrinter);

   //------------------------------------------------------------------------------
   /**
    * @brief Reconcile cancellation with the worker's final commit status.
    *
    * @param aError Worker failure text, empty on success or cancellation.
    */
   //------------------------------------------------------------------------------
   void finishSave(const QString &aError);

   //------------------------------------------------------------------------------
   /**
    * @brief Transfer the completed project into the window and restore the plate draft.
    *
    * @param aLoaded Completed project moved into the window.
    * @param aDraft Saved mapping, palette and part overrides for the chosen plate.
    */
   //------------------------------------------------------------------------------
   void displayProject(Project &aLoaded, const PlateDraft &aDraft);
};
} // namespace ColorMapper

#endif // COLORMAPPER_MAINWINDOW_HPP

// UNCLASSIFIED

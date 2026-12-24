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
   QWidget *mReviewPanel = nullptr;
   QLabel *mSummary = nullptr;
   QLabel *mChecks = nullptr;
   QTableWidget *mAssignments = nullptr;

   /**
    * Build the stage selector and connect it to the shared document.
    * @param aLayout Main window layout.
    */
   void buildSteps(QVBoxLayout *aLayout);
   /**
    * Add the export summary and persistent action bar.
    * @param aPanel Inspector layout.
    */
   void buildReview(QVBoxLayout *aPanel);
   /**
    * Change the inspector without replacing the document, camera or history.
    * @param aStage Requested workflow stage.
    */
   void setStage(Stage aStage);
   /** Follow the active navigation button or the primary action. */
   void navigate();
   /** Update the review table and export checks from the live preview state. */
   void refreshReview();
   /** Review a complete mapping or focus the first incomplete row. */
   void reviewProject();

public:
   /**
    * Initialize MainWindow for editing 3MF projects.
    * @param aParent Owning Qt widget.
    */
   explicit MainWindow(QWidget *aParent = nullptr);

private:
   /** Restore the window before its first show. Qt adjusts the geometry
   * for the available screens and scales the pane sizes to fit. */
   void restoreWindowLayout();

   /** Save the last two-pane layout even when closing in enlarged mode. */
   void saveWindowLayout();

   /**
    * Seed the color picker with filament swatches.
    */
   static void populatePrusamentCustomColors();

   /**
    * @return Button for opening the corresponding swatch editor.
    */
   static QPushButton *editButton();

   QLabel *mCount = nullptr;
   QLabel *mLink = nullptr;
   QFrame *mNav = nullptr;
   int mToolCount = 8;
   QScrollArea *mRackScroll = nullptr;

   QComboBox *mProfile = nullptr;
   Palette mDefaultColors;
   QAction *mCreateProfile = nullptr;
   QAction *mRenameProfile = nullptr;
   QAction *mDuplicateProfile = nullptr;
   QAction *mDeleteProfile = nullptr;
   QAction *mExportCurrent = nullptr;
   QAction *mExportAll = nullptr;
   QAction *mImportProfiles = nullptr;

   /**
    * Show the application version, purpose and developer.
    */
   void showAbout();

   /** Rebuild from the authoritative state after edits, undo and redo. */
   void syncProfileList();

   /**
    * Import or export profiles chosen from the profile menu.
    * @param aAction Menu command selected by the user.
    */
   void transferProfiles(QAction *aAction);

   /**
    * Stage the entire change until all prompts have been accepted.
    * @param aAction Menu command selected by the user.
    */
   void manageProfile(QAction *aAction);

   /**
    * Activate the requested printer after checking affected assignments.
    * @param aIndex Zero-based selection index.
    */
   void switchProfile(int aIndex);

   /**
    * Use the same loss checks for new profiles, deletions and ordinary switches.
    * @param aProfiles Saved printers and active index.
    * @param aDelete Name of the profile being removed.
    */
   void applyProfileChange(const PrinterProfiles &aProfiles, const QString &aDelete = QString());

   /** Show the scope before a spool click can make an edit. */
   void updatePrompt();
   /** Edit the current printer’s loaded spools as a single undoable change. */
   void editFilaments();
   QAction *mOpticalMode = nullptr;
   /** Refresh swatches and both views without remapping manual assignments. */
   void changeOptics();

   QAction *mAuthorColors = nullptr;
   QAction *mFileColors = nullptr;

   /** Inspect the original file without changing the editable source or printer palettes. */
   void showFileColors();
   int mKnownColors = 0;

   /** The file palette is immutable. A restored plate draft can differ from it. */
   void restoreAuthorColors();

   QPushButton *mMixButton = nullptr;
   QScrollArea *mMixStrip = nullptr;
   QList<QPushButton *> mMixButtons;

   /**
    * Open the recipe editor and commit accepted changes.
    */
   void editMixes();

   /**
    * @param aTool One-based tool ID.
    * @return Source blend description or an empty string for physical tools.
    */
   QString originalMixTip(int aTool) const;

   /**
    * Rebuild virtual tool buttons for the current recipes.
    * @param aColors Palette indexed by tool ID.
    */
   void refreshMixButtons(const Palette &aColors);

   PrinterButton *mTarget = nullptr;

   /**
    * @return Printer identity recorded by the source project.
    */
   QString originalPrinter() const;

   /**
    * @return Printer preset currently shown on the main screen.
    */
   QString displayedPreset() const;

   /**
    * Update the model image and nozzle label.
    */
   void refreshPrinterTarget();

   /**
    * Prompt for a printer model and nozzle size.
    */
   void chooseTarget();

   /**
    * Edit source and printer palettes as a single operation.
    */
   void editSetup();

   /** Restore the dropdown without triggering another match during undo or redo. */
   void syncMatchMode();

   /**
    * Refresh the window after a profile or palette change.
    */
   void syncSetup();

   /**
    * @param aObject Watched child object.
    * @param aEvent Qt event being processed.
    * @return True when the window handled the child event.
    */
   bool eventFilter(QObject *aObject, QEvent *aEvent) override;

   /**
    * Synchronize the tool icon, label and color description.
    * @param aSlot Tool row to update.
    * @param aPrinter True for the printer side.
    */
   void updateButtonAppearance(ToolSlot &aSlot, bool aPrinter);

   /**
    * Build rows only for referenced tools. A separate scrollbar keeps the
    * printer buttons available while scrolling a long list of sources.
    * @param aUsedToolNumbers Referenced source IDs.
    */
   void setVisibleSourceTools(const QSet<int> &aUsedToolNumbers);

   /**
    * Persist the active printer and loaded colors.
    */
   void savePrinterRack();

   /**
    * Rebuild available destinations for every source row.
    * @param aResetToIdentity Whether to restore the initial mapping.
    */
   void refreshTargetDropdowns(bool aResetToIdentity = false);

   /**
    * Apply a color edit, undo or redo to the controls and persistent spool rack.
    * refreshTargetDropdowns blocks combo signals and preserves the tool numbers.
    * @param aTool One-based tool ID.
    * @param aPrinter True for the printer side.
    * @param aColor Filament RGB value.
    */
   void syncSwatch(int aTool, bool aPrinter, const QColor &aColor);

   /**
    * Edit one color without changing its tool ID.
    * @param aIndex Zero-based selection index.
    * @param aPrinter True for the printer side.
    */
   void editSwatch(int aIndex, bool aPrinter);
   /**
    * Open the clicked printer slot in the color chooser.
    */
   void editPrinter();
   /**
    * Open the clicked source swatch in the color chooser.
    */
   void editSource();

   QAction *mClear = nullptr;
   /**
    * Keep tool selection separate from editing the adjacent swatch.
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    * @return Selectable tool control.
    */
   QPushButton *toolButton(int aNumber, bool aPrinter);

   QLabel *mPrinterGroup = nullptr;
   int mPendingSource = 0;
   QPushButton *mPartOnly = nullptr;
   QAction *mResetParts = nullptr;
   /**
    * Explain why a linked mesh cannot be changed independently.
    */
   void linkedPart();

   /** Clear any pending click and show the full preview after a history step.
   * The part being restored may differ from the current selection. */
   void undoEdit();
   /**
    * Reapply the next command and clear the pending selection.
    */
   void redoEdit();
   /**
    * Clear local overrides while preserving whole-tool assignments.
    */
   void resetParts();

   /**
    * Arm one spool assignment from Original or a whole-tool row.
    * @param aSource Source tool ID.
    */
   void beginAssignment(int aSource);

   /**
    * Disarm the pending source click.
    */
   void cancelAssignment();

   /**
    * Synchronize tool selection after a model click.
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   void selectionPicked(int aNumber, bool aPrinter);

   /**
    * Interpret a tool button press using the current assignment scope.
    */
   void chooseTool();

   /**
    * Remove highlighting from the list and both previews.
    */
   void clearSelection();

   /**
    * Link both sides without changing the keyboard selection.
    * @param aButton Button to highlight.
    * @param aSelected Current selection.
    * @param aLinked Whether the tool is linked to the selection.
    */
   void markButton(QPushButton *aButton, bool aSelected, bool aLinked);

   /**
    * Mark the chosen row and its linked printer slots.
    * @param aNumber One-based tool number.
    * @param aPrinter True for the printer side.
    */
   void showSelection(int aNumber, bool aPrinter);

   Comparison *mComparison = nullptr;
   QPushButton *mExpand = nullptr;
   QScrollArea *mTools = nullptr;
   QSplitter *mSplitter = nullptr;
   QList<int> mNormalSizes;
   /**
    * Toggle the tool panel while retaining splitter sizes.
    * @param aExpanded Whether to hide the side panel.
    */
   void expandPreview(bool aExpanded);
   /** Restore all controls without recording a second command for each row. */
   void syncDropdowns();

   /**
    * Whole-tool clicks and dropdowns share the same history path. The
    * comparison still holds the old value when currentIndexChanged fires.
    * @param aSource Source tool ID.
    * @param aTarget Destination tool ID.
    */
   void mapSource(int aSource, int aTarget);

   /**
    * Apply a dropdown destination to its source.
    * @param aIndex Zero-based selection index.
    */
   void selectionChanged(int aIndex);

   /** Initialize a project or refresh swatches without adding a history entry. */
   void updatePreview();
   Project mProject;
   /**
    * @return Physical filament colors keyed by one-based slot number.
    */
   Palette rack() const;
   /**
    * Restore opening assignments and refresh the controls.
    */
   void resetMapping();

   /**
    * Reset and rematch after a change of policy.
    */
   void matchModeChanged();

   /**
    * Match the edited palette to the printer rack.
    */
   void autoMatchClosestColors();

   /**
    * Execute the selected matching policy and report any conflicts.
    * @param aReset Whether to restore the opening state first.
    */
   void runMatch(bool aReset);
   /**
    * A saved folder may have been moved or its drive disconnected.
    * @param aKey Settings key for this dialog.
    * @return Most recent accessible folder.
    */
   QString dialogDirectory(const QString &aKey) const;

   /**
    * Update only the dialog whose operation completed successfully.
    * @param aKey Settings key for this dialog.
    * @param aFile Selected file path.
    */
   static void rememberDirectory(const QString &aKey, const QString &aFile);

   /**
    * Choose a 3MF archive and start loading it.
    */
   void browseInputFile();

   /**
    * @param aData Input data.
    * @return Local 3MF path or an empty string for an unsupported drop.
    */
   static QString droppedProject(const QMimeData *aData);

protected:
   /**
    * Save the window layout before closing.
    * @param aEvent Qt event being processed.
    */
   void closeEvent(QCloseEvent *aEvent) override;

   /**
    * Accept a supported project when the window is idle.
    * @param aEvent Qt event being processed.
    */
   void dragEnterEvent(QDragEnterEvent *aEvent) override;
   /**
    * Open the dropped project.
    * @param aEvent Qt event being processed.
    */
   void dropEvent(QDropEvent *aEvent) override;

public:
   /**
    * Release resources owned by MainWindow.
    */
   ~MainWindow() override;

   /**
    * Start reading a new project without blocking the GUI.
    * @param aName Input archive path.
    * @param aFromDialog Whether to remember the chosen directory.
    */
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

   /**
    * List occupied plates and mark the current one.
    */
   void populatePlateMenu();

   /**
    * Request a single occupied plate from the open project.
    * @param aProject Project being processed.
    * @param aPlate Build plate ID or selection mode.
    */
   void loadPlate(const Project &aProject, int aPlate);

   /**
    * Switch plates while retaining the current draft.
    * @param aAction Menu command selected by the user.
    */
   void switchPlate(QAction *aAction);

   /**
    * Keep drafts only for this open archive. Never carry leaf IDs to a
    * different file, even if its plate names or path happen to match.
    * @param aPlate Build plate ID or selection mode.
    * @param aDraft Staged changes.
    * @return True if the plate draft can be restored.
    */
   bool prepareDraft(int aPlate, PlateDraft &aDraft);

   ProjectWorker mWorker;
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

   /**
    * Initialize progress and lock conflicting controls.
    * @param aPath File path.
    * @param aSaving True for a save operation.
    */
   void startOperation(const QString &aPath, bool aSaving);

   /**
    * Synchronize control availability with file activity.
    * @param aBusy Whether a file operation is running.
    */
   void setBusy(bool aBusy);
   /**
    * Display the latest worker stage and percentage.
    * @param aPercent Progress from 0 to 100.
    * @param aStage Description of the current operation.
    */
   void showProgress(int aPercent, const QString &aStage);
   /**
    * Request cancellation of the active file operation.
    */
   void cancelOperation();
   /**
    * Apply worker results and wait for new geometry when needed.
    */
   void finishOperation();

   /** Complete an open only after the new scene has reached both panes. */
   void finishPreview();

   /**
    * Validate the assignments and prompt for a mapped output file.
    */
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

   void editProfile(PrinterProfiles &aProfiles, const PrinterProfile &aCurrent, bool aCreate, bool aRename);
   void scrollToSelection(int aNumber, bool aPrinter);
   void finishSave(const QString &aError);
   void displayProject(Project &aLoaded, const PlateDraft &aDraft);
};
} // namespace ColorMapper

#endif // COLORMAPPER_MAINWINDOW_HPP

// UNCLASSIFIED

#include "MixDialog.h"
#include "TargetPicker.h"
#include "PrinterButton.h"
#include "ProfileTransfer.h"
#include <QCheckBox>
#include "ColorSetup.h"
#include "Studio.h"
#include "Comparison.h"
#include "Project.h"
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
#include "PlatePicker.h"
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

namespace
{
/** Exclude unwanted rows even when the platform keeps nonmatching files
 * in the source model as disabled entries. Always allow folder navigation. */
class ProjectFileFilter final : public QSortFilterProxyModel
{
public:
  explicit ProjectFileFilter(QObject *aParent) : QSortFilterProxyModel(aParent) {}

protected:
  bool filterAcceptsRow(int aRow, const QModelIndex &aParent) const override
  {
    const QFileSystemModel *tFiles = qobject_cast<const QFileSystemModel *>(sourceModel());
    bool tShow = false;
    if (tFiles)
    {
      const QModelIndex tIndex = tFiles->index(aRow, 0, aParent);
      tShow = tFiles->isDir(tIndex) ||
              tFiles->fileName(tIndex).endsWith(".3mf", Qt::CaseInsensitive);
    }
    return tShow;
  }
};

/** Apply the same row filter to the list and detail views of both dialogs. */
void filterProjectFiles(QFileDialog &aDialog)
{
  aDialog.setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
  aDialog.setNameFilter("3MF projects (*.3mf *.3MF *.3Mf *.3mF)");
  aDialog.setProxyModel(new ProjectFileFilter(&aDialog));
}
} // namespace

struct ToolSlot
{
  ToolSlot(int aNumber, QString aCode, QColor aColor)
      : number(aNumber), code(aCode), color(aColor)
  {
  }
  int number;   // 1-based source ID or INDX slot
  QString code; // PrusaSlicer mmu_segmentation whole-triangle code
  QColor color;
  QPushButton *slotLabel = nullptr;
  QPushButton *colorBtn = nullptr;
  QLabel *arrowLabel = nullptr;
  QComboBox *targetCombo = nullptr;
};

/** The worker uses a private snapshot. The GUI reads the result after wait(). */
class ProjectWorker : public QThread, private LoadProgress
{
  Q_OBJECT
public:
  void begin(const QString &aPath, const Project &aProject = Project(),
             const Mapping &aMap = Mapping(), const Palette &aRack = Palette(),
             const PartEdits &aEdits = PartEdits(), int aPlate = -1,
             const QJsonArray &aMixes = QJsonArray())
  {
    mPlate = aPlate;
    mMixes = aMixes;
    mSaving = !aProject.path.isEmpty();
    mStopped = false;
    mMap = aMap;
    mRack = aRack;
    mEdits = aEdits;
    mPath = aPath;
    mError.clear();
    mResult = aProject;
    mLast = -1;
    mStage.clear();
    start();
  }

  Project takeResult()
  {
    mEdits.clear();
    mMap.clear();
    mRack.clear();
    return std::move(mResult);
  }
  bool stopped() const { return mStopped; }
  QString error() const { return mError; }

signals:
  void progress(int aPercent, const QString &aStage);

private:
  struct Canceled
  {
  };
  QString mPath, mError;
  Project mResult;
  int mPlate = -1;
  Mapping mMap;
  Palette mRack;
  QJsonArray mMixes;
  PartEdits mEdits;
  bool mSaving = false, mStopped = false;
  int mLast = -1;
  QString mStage;

  void report(int aPercent, const QString &aStage) override
  {
    if (isInterruptionRequested())
      throw Canceled();
    if (aPercent > mLast || (aPercent == mLast && aStage != mStage))
    {
      mLast = aPercent;
      mStage = aStage;
      emit progress(aPercent, aStage);
    }
  }

  void run() override
  {
    try
    {
      if (mSaving)
        mResult.save(mPath, mMap, mRack, mEdits, this, mMixes);
      else
        mResult = Project::load(mPath, this, mPlate);
    }
    catch (const Canceled &)
    {
      mStopped = true;
    }
    catch (const std::exception &e)
    {
      mError = QString::fromUtf8(e.what());
    }
    catch (...)
    {
      mError = "Unexpected error while processing the project.";
    }
  }
};

class MainWindow : public QWidget
{
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr) : QWidget(parent)
  {
    setWindowTitle(QApplication::applicationDisplayName());
    resize(1360, 880);
    setMinimumWidth(790);
    populatePrusamentCustomColors();

    // Printer tools (loaded in your Prusa Core One INDX 8, T1..T8)
    printerTools = {
        {1, "4", QColor("#FA6831")},  // T1: Prusa Orange
        {2, "8", QColor("#262729")},  // T2: Galaxy Black
        {3, "0C", QColor("#F4F4F4")}, // T3: Signal White
        {4, "1C", QColor("#8E9194")}, // T4: Pearl Mouse
        {5, "2C", QColor("#C82528")}, // T5: Lipstick Red
        {6, "3C", QColor("#0072B8")}, // T6: Azure Blue
        {7, "4C", QColor("#2E8B57")}, // T7: Simply Green
        {8, "5C", QColor("#F5C315")}  // T8: Pineapple Yellow
    };

    // Retain inactive tool colors so switching back restores the previous spools.
    for (int i = 9; i <= Project::MaxTools; ++i)
      printerTools.append(ToolSlot(i, QString::number(i-3,16).toUpper()+"C",
                                   i <= QColorDialog::customCount() ? QColorDialog::customColor(i-1)
                                      : QColor::fromRgb(QColor::fromHsv((i*137)%360,175,225).rgb())));
    for (const ToolSlot &tTool : printerTools)
      mDefaultColors[tTool.number] = tTool.color;
    QSettings tSettings("Salt City Software", MAPPER_APP_NAME);
    PrinterProfiles tProfiles;
    tProfiles.load(tSettings, mDefaultColors);
    const PrinterProfile &tActive = tProfiles.printers.at(tProfiles.active);
    mToolCount = tActive.count;
    for (ToolSlot &tTool : printerTools)
      tTool.color = tActive.colors.value(tTool.number);

    QVBoxLayout *tRoot = new QVBoxLayout(this);
    QMenuBar *tMenuBar = new QMenuBar(this);
    if (!tMenuBar->isNativeMenuBar())
      tMenuBar->setStyleSheet("QMenuBar,QMenu {color:#fafafa;background:#191a1d;}"
          "QMenuBar::item:selected,QMenu::item:selected {background:#b94d06;}");
    QMenu *tHelp = tMenuBar->addMenu("&Help");
    QAction *tAbout = new QAction("About 3MFColorMixMapper",tHelp);
    tAbout->setMenuRole(QAction::AboutRole);
    tHelp->addAction(tAbout);
    connect(tAbout,&QAction::triggered,this,&MainWindow::showAbout);
    tRoot->setMenuBar(tMenuBar);
    mBody = new QWidget(this);
    tRoot->addWidget(mBody, 1);
    QVBoxLayout *mainLayout = new QVBoxLayout(mBody);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    tRoot->setContentsMargins(0,0,0,0);
    tRoot->setSpacing(0);
    mainLayout->setSpacing(0);
    mBody->setObjectName("body");
    mBody->setStyleSheet(Studio::theme());

    QHBoxLayout *header = new QHBoxLayout;
    header->setContentsMargins(16,7,14,7);
    header->setSpacing(8);
    mainLayout->addLayout(header);
    QLabel *logo = new QLabel;
    logo->setPixmap(Studio::icon(Studio::Logo).pixmap(32,32));
    header->addWidget(logo);
    header->addWidget(new QLabel("<span style='font-size:19px'><b>3MFColorMixMapper</b></span>"));
    header->addSpacing(16);
    QPushButton *browseBtn = Studio::action(header, Studio::Folder, "Open a 3MF project", "Open");
    browseBtn->setShortcut(QKeySequence::Open);
    inputPathEdit = new QLineEdit;
    inputPathEdit->setReadOnly(true);
    inputPathEdit->setAlignment(Qt::AlignCenter);
    inputPathEdit->setPlaceholderText("Open or drop a .3mf project");
    inputPathEdit->setAcceptDrops(false);
    setAcceptDrops(true);
    header->addWidget(inputPathEdit, 1);
    mPlateButton = new QPushButton;
    mPlateButton->setObjectName("choosePlate");
    mPlateButton->setAccessibleName("Switch build plate");
    mPlateButton->setMenu(new QMenu(mPlateButton));
    mPlateButton->menu()->setStyleSheet("QMenu {color:white;background:#202125;}"
        "QMenu::item {padding:7px 22px;} QMenu::item:selected {background:#b94d06;}");
    connect(mPlateButton->menu(), &QMenu::triggered, this, &MainWindow::switchPlate);
    mPlateButton->hide();
    header->addWidget(mPlateButton);
    QPushButton *tColors = Studio::action(header, Studio::Edit, "Edit colors and printer tools",
                                          "Colors && tools");
    connect(tColors, &QPushButton::clicked, this, &MainWindow::editSetup);
    QPushButton *tUndo = Studio::action(header, Studio::Undo, "Undo");
    QPushButton *tRedo = Studio::action(header, Studio::Redo, "Redo");
    tUndo->setEnabled(false);
    tRedo->setEnabled(false);
    tUndo->setShortcut(QKeySequence::Undo);
    tRedo->setShortcut(QKeySequence::Redo);
    processBtn = Studio::action(header, Studio::Save, "Map tools and save as", "Save mapped 3MF");
    processBtn->setObjectName("save");
    processBtn->setShortcut(QKeySequence::SaveAs);
    processBtn->setEnabled(false);

    QFrame *controls = new QFrame;
    controls->setObjectName("controls");
    QHBoxLayout *tControls = new QHBoxLayout(controls);
    tControls->setContentsMargins(0,7,0,0);
    QPushButton *whole = new QPushButton("Whole tool");
    mPartOnly = new QPushButton("Part only");
    Studio::pairButtons(controls, whole, mPartOnly);
    mPartOnly->setToolTip("Limit a click in Original to the connected area using that source color.");
    tControls->addWidget(whole);
    tControls->addWidget(mPartOnly);
    mResetParts = new QPushButton("Reset parts");
    mResetParts->setEnabled(false);
    tControls->addWidget(mResetParts);
    tControls->addStretch();
    mCount = new QLabel;
    mCount->setTextFormat(Qt::RichText);
    mCount->setObjectName("count");
    mClear = new QPushButton("Clear selection");
    mClear->setEnabled(false);
    tControls->addWidget(mClear);
    QHBoxLayout *tHeading = new QHBoxLayout;
    QLabel *tTitle = new QLabel("Color mapping");
    tTitle->setObjectName("title");
    tHeading->addWidget(tTitle);
    tHeading->addSpacing(6);
    tHeading->addWidget(mCount);
    tHeading->addStretch();
    mFileColors = new QPushButton("File colors");
    mFileColors->setObjectName("match");
    mFileColors->setToolTip("Inspect all file colors and where each tool is referenced");
    connect(mFileColors,&QPushButton::clicked,this,&MainWindow::showFileColors);
    tHeading->addWidget(mFileColors);
    QHBoxLayout *tMatchRow = new QHBoxLayout;
    mMatchMode = new QComboBox;
    mMatchMode->setAccessibleName("Auto-match mode");
    mMatchMode->addItem("Physical colors only",int(ColorMix::Mode::Physical));
    mMatchMode->addItem("Virtual only when needed",int(ColorMix::Mode::Needed));
    mMatchMode->addItem("All virtual colors",int(ColorMix::Mode::All));
    mMatchMode->setCurrentIndex(1);
    mMatchMode->setEnabled(false);
    mMatchMode->setToolTip("Physical uses the closest loaded spool and removes virtual tools.\n"
                           "When needed adds a blend if it improves a missing color.\n"
                           "All uses blends even for exact matches.\nChanging modes resets this plate and matches immediately. Undo restores your edits.");
    tMatchRow->addWidget(mMatchMode,1);
    autoMatchBtn = Studio::action(tMatchRow, Studio::Match, "Auto-match colors", "Auto-match");
    autoMatchBtn->setObjectName("match");
    autoMatchBtn->setEnabled(false);
    mResetMapping = new QPushButton("Reset mapping");
    mResetMapping->setEnabled(false);
    mResetMapping->setToolTip("Restore this plate's opening colors and assignments. Clear part overrides "
                              "and custom blends. Keep the current printer, spools and mode. Undo is available.");
    tMatchRow->addWidget(mResetMapping);

    mSplitter = new QSplitter(Qt::Vertical, mBody);
    mSplitter->setChildrenCollapsible(false);
    mSplitter->setHandleWidth(4);
    mComparison = new Comparison(mSplitter);
    mComparison->initializeProfiles(tProfiles);
    mNav = new QFrame(mComparison);
    mNav->setObjectName("nav");
    QHBoxLayout *nav = new QHBoxLayout(mNav);
    nav->setContentsMargins(8,5,8,5);
    QPushButton *orbit = Studio::action(nav, Studio::Orbit, "Rotate");
    QPushButton *pan = Studio::action(nav, Studio::Pan, "Pan");
    Studio::pairButtons(mNav, orbit, pan);
    connect(pan, &QPushButton::toggled, mComparison, &Comparison::setPanMode);
    QPushButton *zoom = Studio::action(nav, Studio::Zoom, "Zoom in (scroll to zoom out)");
    connect(zoom, &QPushButton::clicked, mComparison, &Comparison::zoomIn);
    mExpand = Studio::action(nav, Studio::Expand, "Enlarge preview");
    mExpand->setCheckable(true);
    QPushButton *tReset = Studio::action(nav, Studio::Reset, "Reset view");
    mLink = new QLabel(mComparison);
    mLink->setAttribute(Qt::WA_TransparentForMouseEvents);
    QPixmap chain(80,80);
    chain.fill(Qt::transparent);
    QPainter painter(&chain);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(40,40);
    painter.setPen(QPen(QColor("#777"),2));
    painter.setBrush(QColor("#1a1b1d"));
    painter.drawEllipse(-38,-38,76,76);
    painter.rotate(-45);
    painter.setPen(QPen(Qt::white,3));
    painter.drawRoundedRect(-20,-7,17,14,6,6);
    painter.drawRoundedRect(3,-7,17,14,6,6);
    painter.drawLine(-10,0,10,0);
    painter.end();
    chain.setDevicePixelRatio(2);
    mLink->setPixmap(chain);
    mLink->resize(40,40);
    mComparison->installEventFilter(this);
    // Let Qt finish the paint event before changing the progress bar or layout.
    connect(mComparison, &Comparison::previewsPainted, this, &MainWindow::finishPreview,
            Qt::QueuedConnection);
    mComparison->setToolTip("Drag to rotate, scroll to zoom, Shift-drag to pan.");
    QUndoStack &tHistory = mComparison->history();
    connect(&tHistory, &QUndoStack::canUndoChanged, tUndo, &QPushButton::setEnabled);
    connect(&tHistory, &QUndoStack::canRedoChanged, tRedo, &QPushButton::setEnabled);
    connect(mComparison, &Comparison::configurationChanged, this, &MainWindow::syncSetup);
    connect(mComparison, &Comparison::swatchChanged, this, &MainWindow::syncSwatch);
    connect(mComparison, &Comparison::mappingChanged, this, &MainWindow::syncDropdowns);
    connect(mComparison, &Comparison::partEditsChanged, mResetParts, &QPushButton::setEnabled);
    connect(tUndo, &QPushButton::clicked, this, &MainWindow::undoEdit);
    connect(tRedo, &QPushButton::clicked, this, &MainWindow::redoEdit);
    connect(mComparison, &Comparison::toolSelected, this, &MainWindow::selectionPicked);
    connect(mPartOnly, &QPushButton::toggled, mComparison, &Comparison::setPartMode);
    connect(mResetParts, &QPushButton::clicked, this, &MainWindow::resetParts);
    connect(mComparison, &Comparison::sharedMesh, this, &MainWindow::linkedPart);
    connect(mComparison, &Comparison::originalPicked, this, &MainWindow::beginAssignment);
    connect(mClear, &QPushButton::clicked, this, &MainWindow::clearSelection);
    QShortcut *tEscape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(tEscape, &QShortcut::activated, this, &MainWindow::clearSelection);
    mTools = new QScrollArea(mSplitter);
    mTools->setWidgetResizable(true);
    mTools->setFrameShape(QFrame::NoFrame);
    mTools->setMinimumHeight(255);
    mSplitter->setStretchFactor(0,1);
    mSplitter->setStretchFactor(1,1);
    QWidget *tPanel = new QWidget();
    mTools->setWidget(tPanel);
    mSplitter->addWidget(mComparison);
    mSplitter->addWidget(mTools);
    mSplitter->setSizes(QList<int>() << 410 << 500);
    mainLayout->addWidget(mSplitter, 1);
    connect(tReset, &QPushButton::clicked, mComparison, &Comparison::resetView);
    connect(mExpand, &QPushButton::toggled, this, &MainWindow::expandPreview);

    tPanel->setObjectName("panel");
    QPalette dark = tPanel->palette();
    dark.setColor(QPalette::Window, QColor("#131416"));
    dark.setColor(QPalette::Base, QColor("#131416"));
    mTools->setPalette(dark);
    tPanel->setPalette(dark);
    tPanel->setAutoFillBackground(true);
    tPanel->setAttribute(Qt::WA_StyledBackground);
    QHBoxLayout *panel = new QHBoxLayout(tPanel);
    panel->setContentsMargins(4,4,4,4);
    panel->setSpacing(8);
    QFrame *tMapping = new QFrame;
    tMapping->setObjectName("mapping");
    panel->addWidget(tMapping,53);
    QVBoxLayout *tLeft = new QVBoxLayout(tMapping);
    tLeft->setContentsMargins(15,12,15,10);
    tLeft->setSpacing(8);
    tLeft->addLayout(tHeading);
    tLeft->addLayout(tMatchRow);
    QFrame *tColumns = new QFrame;
    tColumns->setObjectName("columns");
    QHBoxLayout *tLabels = new QHBoxLayout(tColumns);
    tLabels->setContentsMargins(12,4,12,4);
    QHBoxLayout *tSourceHeader = new QHBoxLayout;
    tSourceHeader->addWidget(new QLabel("3MF color"));
    tSourceHeader->addStretch();
    mAuthorColors = new QPushButton("Use author colors");
    mAuthorColors->setObjectName("authorColors");
    mAuthorColors->setStyleSheet(
        "QPushButton {font-size:13px; padding:4px 8px; border:1px solid #838487;}"
        "QPushButton:hover {border-color:#ff7818; background:#444549;}");
    connect(mAuthorColors,&QPushButton::clicked,this,&MainWindow::restoreAuthorColors);
    tSourceHeader->addWidget(mAuthorColors);
    tLabels->addLayout(tSourceHeader,1);
    tLabels->addSpacing(60);
    tLabels->addWidget(new QLabel("Printer tool"),1);
    tLeft->addWidget(tColumns);
    emptyPlaceholderLabel = new QLabel("Open a 3MF file to see its source tools.");
    emptyPlaceholderLabel->setAlignment(Qt::AlignCenter);
    tLeft->addWidget(emptyPlaceholderLabel,1);
    mSourceScroll = new QScrollArea;
    mSourceScroll->setWidgetResizable(true);
    mSourceScroll->setFrameShape(QFrame::NoFrame);
    mSourceScroll->setMinimumHeight(64);
    tLeft->addWidget(mSourceScroll,1);
    tLeft->addWidget(controls);

    QFrame *rackPanel = new QFrame;
    rackPanel->setObjectName("rack");
    panel->addWidget(rackPanel,47);
    QVBoxLayout *rackLayout = new QVBoxLayout(rackPanel);
    rackLayout->setContentsMargins(14,12,14,10);
    rackLayout->setSpacing(8);
    mProfile = new QComboBox;
    mProfile->setObjectName("profile");
    mProfile->setAccessibleName("Saved printer profiles");
    mProfile->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    mProfile->setMinimumHeight(38);
    mProfile->setFocusPolicy(Qt::StrongFocus);
    mProfile->installEventFilter(this);
    connect(mProfile,static_cast<void (QComboBox::*)(int)>(&QComboBox::activated),
            this,&MainWindow::switchProfile);
    QHBoxLayout *tHeader = new QHBoxLayout;
    QLabel *tProfileLabel = new QLabel("Profile");
    tProfileLabel->setBuddy(mProfile);
    tHeader->addWidget(tProfileLabel);
    tHeader->addWidget(mProfile,1);
    QPushButton *tManage = new QPushButton("Manage");
    tManage->setObjectName("manageProfiles");
    tManage->setMinimumHeight(38);
    tManage->setAccessibleName("Manage printer profiles");
    tManage->setToolTip("Manage, import or export printer profiles");
    QMenu *tMenu = new QMenu(tManage);
    tMenu->setStyleSheet("QMenu {background:#222327;color:white;border:1px solid #606166;}"
        "QMenu::item {padding:8px 24px;} QMenu::item:selected {background:#b94d06;}"
        "QMenu::item:disabled {color:#919397;} QMenu::separator {height:1px;background:#525356;}");
    mCreateProfile = tMenu->addAction("Create profile…");
    mRenameProfile = tMenu->addAction("Rename profile…");
    mDuplicateProfile = tMenu->addAction("Duplicate profile…");
    tMenu->addSeparator();
    mDeleteProfile = tMenu->addAction("Delete profile…");
    tMenu->addSeparator();
    mExportCurrent = tMenu->addAction("Export current profile…");
    mExportAll = tMenu->addAction("Export all profiles…");
    mImportProfiles = tMenu->addAction("Import profiles…");
    connect(tMenu,&QMenu::triggered,this,&MainWindow::manageProfile);
    tManage->setMenu(tMenu);
    tHeader->addWidget(tManage);
    syncProfileList();
    mMixButton = new QPushButton("+ ColorMix");
    mMixButton->setMinimumHeight(38);
    mMixButton->setObjectName("match");
    mMixButton->setToolTip("Create virtual extruders from two or three physical spools");
    connect(mMixButton,&QPushButton::clicked,this,&MainWindow::editMixes);
    tHeader->addWidget(mMixButton);
    rackLayout->addLayout(tHeader);
    mTarget = new PrinterButton(rackPanel);
    connect(mTarget,&QPushButton::clicked,this,&MainWindow::chooseTarget);
    rackLayout->insertWidget(0,mTarget);
    refreshPrinterTarget();
    mMixStrip = new QScrollArea;
    mMixStrip->setFrameShape(QFrame::NoFrame);
    mMixStrip->setFixedHeight(55);
    mMixStrip->setWidgetResizable(true);
    mMixStrip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rackLayout->addWidget(mMixStrip);
    QFrame *tRule = new QFrame;
    tRule->setFixedHeight(1);
    tRule->setStyleSheet("background:#525356;");
    rackLayout->addWidget(tRule);
    mPrinterGroup = new QLabel;
    mPrinterGroup->setObjectName("prompt");
    mPrinterGroup->setTextFormat(Qt::RichText);
    rackLayout->addWidget(mPrinterGroup);
    mRackScroll = new QScrollArea;
    mRackScroll->setFrameShape(QFrame::NoFrame);
    mRackScroll->setWidgetResizable(true);
    mRackScroll->setMinimumHeight(110);
    QWidget *tSpools = new QWidget;
    tSpools->setObjectName("spools");
    mRackScroll->setWidget(tSpools);
    tSpools->setAutoFillBackground(false);
    rackLayout->addWidget(mRackScroll,1);
    QGridLayout *tSpoolLayout = new QGridLayout(tSpools);
    tSpoolLayout->setContentsMargins(0,0,0,0);
    tSpoolLayout->setSpacing(8);
    tSpoolLayout->setSizeConstraint(QLayout::SetMinimumSize);
    for (int i = 0; i < printerTools.size(); ++i)
    {
      ToolSlot &slot = printerTools[i];
      slot.slotLabel = toolButton(i+1, true);
      slot.slotLabel->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
      slot.slotLabel->setMinimumSize(98,104);
      slot.colorBtn = editButton();
      slot.colorBtn->setProperty("row", i);
      connect(slot.colorBtn, &QPushButton::clicked, this, &MainWindow::editPrinter);
      updateButtonAppearance(slot, true);
      QWidget *tCell = new QWidget;
      QGridLayout *column = new QGridLayout(tCell);
      column->setContentsMargins(0,0,0,0);
      column->addWidget(slot.slotLabel,0,0);
      column->addWidget(slot.colorBtn,0,0,Qt::AlignLeft|Qt::AlignTop);
      tSpoolLayout->addWidget(tCell,i/4,i%4);
      tCell->setVisible(i < mToolCount);
    }

    // Start with NO tools shown on the left side until a 3MF file is loaded
    setVisibleSourceTools({});
    refreshTargetDropdowns(true);
    updatePreview(); // Printer swatches can be edited before opening the first project.

    QHBoxLayout *bottomLayout = new QHBoxLayout();
    mProgress = new QProgressBar(this);
    mProgress->setRange(0, 100);
    mProgress->setMinimumHeight(24);
    mProgress->hide();
    mDismiss.setSingleShot(true);
    connect(&mDismiss, &QTimer::timeout, mProgress, &QWidget::hide);
    mStop = new QPushButton("Cancel loading", this);
    mStop->hide();
    bottomLayout->addWidget(mProgress, 1);
    bottomLayout->addWidget(mStop);
    tRoot->addLayout(bottomLayout);
    connect(mStop, &QPushButton::clicked, this, &MainWindow::cancelOperation);
    connect(&mWorker, &ProjectWorker::progress, this, &MainWindow::showProgress,
            Qt::QueuedConnection);
    connect(&mWorker, &QThread::finished, this, &MainWindow::finishOperation,
            Qt::QueuedConnection);

    statusLabel = new QLabel(
        "Use the pencil beside a tool number to set its filament color.", this);
    statusLabel->setStyleSheet("background:#0e0f11;color:#bfc0c2;padding:3px 16px;font-size:12px;");
    statusLabel->setTextFormat(Qt::PlainText);
    statusLabel->setWordWrap(true);
    tRoot->addWidget(statusLabel);

    connect(browseBtn, &QPushButton::clicked, this, &MainWindow::browseInputFile);
    connect(mResetMapping,&QPushButton::clicked,this,&MainWindow::resetMapping);
    connect(mMatchMode,QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,&MainWindow::matchModeChanged);
    connect(autoMatchBtn, &QPushButton::clicked, this, &MainWindow::autoMatchClosestColors);
    connect(processBtn, &QPushButton::clicked, this, &MainWindow::processFile);

    restoreWindowLayout();
    connect(qApp, &QCoreApplication::aboutToQuit, this, &MainWindow::saveWindowLayout);
  }

private:
  /** Restore the window before its first show. Qt adjusts the geometry
   * for the available screens and scales the pane sizes to fit. */
  void restoreWindowLayout()
  {
    QSettings tSettings("Salt City Software", MAPPER_APP_NAME);
    const QByteArray tGeometry = tSettings.value("window/geometry").toByteArray();
    if (!tGeometry.isEmpty())
      restoreGeometry(tGeometry);

    const int tPreview = tSettings.value("window/previewHeight").toInt();
    const int tTools = tSettings.value("window/toolsHeight").toInt();
    if (tPreview > 0 && tTools > 0)
      mSplitter->setSizes(QList<int>() << tPreview << tTools);
  }

  /** Save the last two-pane layout even when closing in enlarged mode. */
  void saveWindowLayout()
  {
    QSettings tSettings("Salt City Software", MAPPER_APP_NAME);
    tSettings.setValue("window/geometry", saveGeometry());
    const QList<int> tSizes = mTools->isHidden() ? mNormalSizes : mSplitter->sizes();
    if (tSizes.size() == 2 && tSizes.at(0) > 0 && tSizes.at(1) > 0)
    {
      tSettings.setValue("window/previewHeight", tSizes.at(0));
      tSettings.setValue("window/toolsHeight", tSizes.at(1));
    }
  }

  static void populatePrusamentCustomColors()
  {
    const QList<QColor> prusamentPalette = {
        QColor("#FA6831"), // 0: Prusa Orange
        QColor("#262729"), // 1: Galaxy Black
        QColor("#F4F4F4"), // 2: Signal White
        QColor("#8E9194"), // 3: Pearl Mouse
        QColor("#54575A"), // 4: Gravity Grey
        QColor("#C82528"), // 5: Lipstick Red
        QColor("#9E1C22"), // 6: Carmine Red
        QColor("#0072B8"), // 7: Azure Blue
        QColor("#1A355E"), // 8: Royal Blue
        QColor("#2E8B57"), // 9: Simply Green
        QColor("#6E9E3B"), // 10: Pistachio Green
        QColor("#F5C315"), // 11: Pineapple Yellow
        QColor("#E3D5B8"), // 12: Vanilla White
        QColor("#5C4033"), // 13: Mystic Brown
        QColor("#5E3A73"), // 14: Mystic Violet
        QColor("#C9B079")  // 15: Oh My Gold
    };

    for (int i = 0; i < prusamentPalette.size() && i < QColorDialog::customCount(); ++i)
    {
      QColorDialog::setCustomColor(i, prusamentPalette[i]);
    }
  }

  static QPushButton *editButton()
  {
    QPushButton *tButton = new QPushButton(Studio::icon(Studio::Edit),QString());
    tButton->setObjectName("pencil");
    tButton->setFixedSize(30,30);
    tButton->setIconSize(QSize(15,15));
    return tButton;
  }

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

  void showAbout()
  {
    QMessageBox::about(this,"About 3MFColorMixMapper",
        QString("<b>3MFColorMixMapper</b> &nbsp; Version %1<p>"
                "Preview and remap 3MF colors to your printer’s loaded filaments.</p>"
                "<p>Developed by Salt City Software</p>").arg(QApplication::applicationVersion()));
  }

  /** Rebuild from the authoritative state after edits, undo and redo. */
  void syncProfileList()
  {
    const PrinterProfiles &tProfiles = mComparison->profiles();
    QSignalBlocker tBlock(mProfile);
    mProfile->clear();
    for (const PrinterProfile &tPrinter : tProfiles.printers)
    {
      mProfile->addItem(tPrinter.name + QString("  ·  %1 slot%2")
          .arg(tPrinter.count).arg(tPrinter.count == 1 ? "" : "s"));
      mProfile->setItemData(mProfile->count()-1,
          tPrinter.targetId.isEmpty() ? QString("Keep original printer") : tPrinter.targetId,
          Qt::ToolTipRole);
    }
    mProfile->setCurrentIndex(tProfiles.active);
    mProfile->setToolTip(mProfile->currentText() + "\nUse Manage to edit profiles");
    mDeleteProfile->setEnabled(tProfiles.printers.size() > 1);
  }

  void transferProfiles(QAction *aAction)
  {
    const bool tImport = aAction == mImportProfiles;
    const bool tAll = aAction == mExportAll;
    const QString tDirectory = tImport ? "dialogs/importProfiles" : "dialogs/exportProfiles";
    QFileDialog tDialog(this);
    tDialog.setOption(QFileDialog::DontUseNativeDialog,true);
    tDialog.setWindowTitle(tImport ? "Import printer profiles" :
                           tAll ? "Export all printer profiles" : "Export current printer profile");
    tDialog.setAcceptMode(tImport ? QFileDialog::AcceptOpen : QFileDialog::AcceptSave);
    tDialog.setFileMode(tImport ? QFileDialog::ExistingFile : QFileDialog::AnyFile);
    tDialog.setDirectory(dialogDirectory(tDirectory));
    tDialog.setNameFilter("3MFColorMixMapper profiles (*.json *.JSON)");
    tDialog.setDefaultSuffix("json");
    if (!tImport)
      tDialog.selectFile(tAll ? "3MFColorMixMapper-Profiles.json" : "3MFColorMixMapper-Profile.json");
    if (tDialog.exec() != QDialog::Accepted || tDialog.selectedFiles().isEmpty())
      return;
    const QString tPath = tDialog.selectedFiles().first();
    const PrinterProfiles &tProfiles = mComparison->profiles();
    try
    {
      if (!tImport)
      {
        if (!tPath.endsWith(".json",Qt::CaseInsensitive))
        {
          QMessageBox::warning(this,"Export profiles","Use a filename ending in .json.");
          return;
        }
        ProfileTransfer::write(tPath,tProfiles,tAll);
        rememberDirectory(tDirectory,tPath);
        statusLabel->setText(QString("Exported %1 printer profile(s) to %2.")
            .arg(tAll ? tProfiles.printers.size() : 1).arg(QFileInfo(tPath).fileName()));
        return;
      }

      ProfileTransfer::Import tDraft = ProfileTransfer::read(tPath,tProfiles);
      rememberDirectory(tDirectory,tPath);
      if (tDraft.added.isEmpty())
      {
        QMessageBox::information(this,"Import profiles","All profiles are already saved on this computer.");
        return;
      }
      const QString tPreferred = tDraft.profiles.printers.at(tDraft.preferred).name;
      QMessageBox tConfirm(QMessageBox::Question,"Import printer profiles",
          QString("Add %1 profile(s)? Existing profiles will be kept.").arg(tDraft.added.size()),
          QMessageBox::Ok | QMessageBox::Cancel,this);
      tConfirm.setTextFormat(Qt::PlainText);
      tConfirm.button(QMessageBox::Ok)->setText("Import");
      tConfirm.setInformativeText(QString("Renamed to avoid conflicts: %1\nAlready saved: %2\n\n%3")
          .arg(tDraft.renamed).arg(tDraft.skipped).arg(tDraft.added.mid(0,5).join("\n")));
      if (tDraft.added.size()>5)
        tConfirm.setDetailedText(tDraft.added.join("\n"));
      QCheckBox *tSwitch = new QCheckBox("Switch to " + QString(tPreferred).replace("&","&&"));
      tConfirm.setCheckBox(tSwitch);
      if (tConfirm.exec() != QMessageBox::Ok)
        return;
      if (tSwitch->isChecked())
        tDraft.profiles.active = tDraft.preferred;
      applyProfileChange(tDraft.profiles);
    }
    catch (const std::exception &aError)
    {
      QMessageBox::warning(this,tImport ? "Import failed" : "Export failed",
                           QString::fromUtf8(aError.what()));
    }
  }

  /** Stage the entire change until all prompts have been accepted. */
  void manageProfile(QAction *aAction)
  {
    if (aAction == mExportCurrent || aAction == mExportAll || aAction == mImportProfiles)
    {
      transferProfiles(aAction);
      return;
    }
    PrinterProfiles tProfiles = mComparison->profiles();
    const PrinterProfile tCurrent = tProfiles.printers.at(tProfiles.active);
    if (aAction == mDeleteProfile)
    {
      if (tProfiles.printers.size() <= 1)
        return;
      tProfiles.printers.removeAt(tProfiles.active);
      if (tProfiles.active == tProfiles.printers.size())
        --tProfiles.active;
      applyProfileChange(tProfiles,QString("Delete “%1” and switch to “%2”?")
          .arg(tCurrent.name,tProfiles.printers.at(tProfiles.active).name));
      return;
    }

    const bool tCreate = aAction == mCreateProfile;
    const bool tRename = aAction == mRenameProfile;
    if (!tCreate && !tRename && aAction != mDuplicateProfile)
      return;

    QDialog tDialog(this);
    tDialog.setWindowTitle(tCreate ? "Create printer profile" :
                           tRename ? "Rename printer profile" : "Duplicate printer profile");
    QFormLayout tForm(&tDialog);
    QLineEdit tName;
    tName.setMinimumWidth(260);
    tName.setMaxLength(64);
    if (tRename)
      tName.setText(tCurrent.name);
    else if (!tCreate)
    {
      QString tCopy = tCurrent.name.left(59) + " copy";
      for (int i = 2; tProfiles.contains(tCopy); ++i)
      {
        const QString tSuffix = QString(" copy %1").arg(i);
        tCopy = tCurrent.name.left(64-tSuffix.size()) + tSuffix;
      }
      tName.setText(tCopy);
    }
    tName.selectAll();
    tForm.addRow("Profile name",&tName);
    QSpinBox tCount;
    tCount.setRange(1,Project::MaxTools);
    tCount.setValue(tCurrent.count);
    if (tCreate)
    {
      tForm.addRow("Filament slots",&tCount);
      tForm.addRow(new QLabel("Starts with default colors and uses the printer from each 3MF."));
    }
    QDialogButtonBox tButtons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    tButtons.button(QDialogButtonBox::Ok)->setText(tCreate ? "Create" : tRename ? "Rename" : "Duplicate");
    connect(&tButtons,&QDialogButtonBox::accepted,&tDialog,&QDialog::accept);
    connect(&tButtons,&QDialogButtonBox::rejected,&tDialog,&QDialog::reject);
    tForm.addRow(&tButtons);
    QString tNewName;
    while (tDialog.exec() == QDialog::Accepted)
    {
      tNewName = tName.text().trimmed();
      if (!tNewName.isEmpty() && !tProfiles.contains(tNewName,tRename ? tProfiles.active : -1))
      {
        if (tRename)
          tProfiles.printers[tProfiles.active].name = tNewName;
        else
        {
          PrinterProfile tNew = tCreate
              ? PrinterProfile{tNewName,"custom",tCount.value(),mDefaultColors,QString()}
              : tCurrent;
          tNew.name = tNewName;
          tProfiles.active = tProfiles.printers.size();
          tProfiles.printers.append(tNew);
        }
        applyProfileChange(tProfiles);
        return;
      }
      QMessageBox::warning(this,"Profile name","Enter a unique name of 1 to 64 characters.");
      tName.selectAll();
      tName.setFocus();
    }
  }

  void switchProfile(int aIndex)
  {
    PrinterProfiles tProfiles = mComparison->profiles();
    if (aIndex < 0 || aIndex >= tProfiles.printers.size() || aIndex == tProfiles.active)
      return;
    tProfiles.active = aIndex;
    applyProfileChange(tProfiles);
  }

  /** Use the same loss checks for new profiles, deletions and ordinary switches. */
  void applyProfileChange(const PrinterProfiles &aProfiles, const QString &aDelete = QString())
  {
    const int tCount = aProfiles.printers.at(aProfiles.active).count;
    QStringList tWarnings;
    const bool tClearMixes = !ColorMix::valid(mComparison->mixes(),tCount);
    if (tCount < mToolCount || tClearMixes)
    {
      const int tLast = tClearMixes ? mToolCount + mComparison->mixes().size() : mToolCount;
      int tMappings = 0, tOverrides = 0;
      for (int tId : mComparison->mapping())
        if (tId > tCount && tId <= tLast)
          ++tMappings;
      for (int tId : mComparison->edits())
        if (tId > tCount && tId <= tLast)
          ++tOverrides;
      if (tMappings)
        tWarnings << QString("Source mappings needing new destinations: %1").arg(tMappings);
      if (tOverrides)
        tWarnings << QString("Part overrides that will revert to their source: %1").arg(tOverrides);
      if (tClearMixes)
        tWarnings << "Incompatible ColorMix recipes will be cleared.";
    }
    if (!aDelete.isEmpty() || !tWarnings.isEmpty())
    {
      QMessageBox tConfirm(QMessageBox::Question,
          aDelete.isEmpty() ? "Switch printer profile?" : "Delete printer profile?",
          aDelete.isEmpty() ? "Switch printer profiles?" : aDelete,
          QMessageBox::Yes | QMessageBox::Cancel,this);
      tConfirm.setTextFormat(Qt::PlainText);
      tConfirm.setInformativeText(tWarnings.join("\n"));
      tConfirm.setDefaultButton(QMessageBox::Cancel);
      if (tConfirm.exec() != QMessageBox::Yes)
      {
        mProfile->setCurrentIndex(mComparison->profiles().active);
        return;
      }
    }
    mComparison->configureProfiles(mComparison->sourceColors(),aProfiles);
  }

  /** Show the scope before a spool click can make an edit. */
  void updatePrompt()
  {
    QString tText = mPartOnly->isChecked() ? "Pick a part in Original" : "Choose a 3MF color or click the model";
    if (mPendingSource)
    {
      const QColor tColor = mComparison->sourceColors().value(mPendingSource);
      tText = QString("<font color='%1'>●</font> &nbsp;%2")
          .arg(tColor.isValid() ? tColor.name() : "#aaa",
               mComparison->hasPart() ? QString("Choose a spool for this part")
                                      : QString("Choose a spool for %1").arg(Studio::colorName(tColor)));
    }
    else if (mComparison->printerSelection())
      tText = QString("Showing sources assigned to T%1").arg(mComparison->selectedTool());
    mPrinterGroup->setText(tText);
  }

  QPushButton *mAuthorColors = nullptr;
  QPushButton *mFileColors = nullptr;

  /** Inspect the original file without changing the editable source or printer palettes. */
  void showFileColors()
  {
    QDialog tDialog(this);
    tDialog.setWindowTitle(mProject.formatName + " file colors");
    tDialog.setStyleSheet(R"(
      QDialog, QLabel { background:#16171a; color:#eff0f2; }
      QTableWidget { background:#202125; alternate-background-color:#28292d; color:white;
                     border:1px solid #45464a; selection-background-color:#783d19; }
      QHeaderView::section { background:#343539; color:white; border:none; padding:8px; }
      QPushButton { color:white; background:#cc5100; border-radius:6px; padding:7px 20px; }
    )");
    QVBoxLayout tLayout(&tDialog);
    QLabel tHint("Original uses the extruder color when available, then the filament color. "
                 "Unused slots are shown here only. Virtual tools use ColorMix recipes.");
    if (mProject.isStudio())
      tHint.setText("Original uses the filament color first, then the extruder color. Only the selected plate is mapped.");
    else if (mProject.format == Project::Standard)
      tHint.setText("Material and color group entries become source tools. Different vertex colors are approximated with four painted regions per triangle.");
    else if (mProject.format == Project::Cura)
      tHint.setText("Cura extruder 0 is T1. Colors from local profiles may be missing. Click a source swatch to enter a missing color.");
    if (!mProject.suggestedColors.isEmpty())
      tHint.setText(tHint.text() + " A dash means no file color. Suggested swatches are editable placeholders.");
    tHint.setWordWrap(true);
    tLayout.addWidget(&tHint);
    QSet<int> tIds = mProject.used;
    for (int tId : mProject.colors.keys())
      tIds.insert(tId);
    QList<int> tSorted = tIds.values();
    std::sort(tSorted.begin(),tSorted.end());
    QTableWidget tTable(tSorted.size(),5);
    tTable.setHorizontalHeaderLabels({"Tool","Original","Extruder","Filament","Referenced by"});
    if (mProject.format == Project::Standard || mProject.format == Project::Cura)
    {
      tTable.hideColumn(2);
      tTable.hideColumn(3);
    }
    tTable.setEditTriggers(QAbstractItemView::NoEditTriggers);
    tTable.setSelectionBehavior(QAbstractItemView::SelectRows);
    tTable.setAlternatingRowColors(true);
    tTable.setShowGrid(false);
    tTable.verticalHeader()->hide();
    tTable.verticalHeader()->setDefaultSectionSize(36);
    tTable.horizontalHeader()->setStretchLastSection(true);
    tTable.setIconSize(QSize(22,22));
    for (int i = 0; i < tSorted.size(); ++i)
    {
      const int tId = tSorted.at(i);
      const int tMix = ColorMix::indexOf(mProject.mixes,tId);
      const QString tLabel = tMix < 0 ? QString("T%1").arg(tId)
                                      : QString("V%1 (T%2)").arg(tMix+1).arg(tId);
      tTable.setItem(i,0,new QTableWidgetItem(tLabel));
      int tColumn = 1;
      for (const QColor &tColor : {mProject.colors.value(tId),mProject.extruderColors.value(tId),
                                   mProject.filamentColors.value(tId)})
      {
        QTableWidgetItem *tCell = new QTableWidgetItem("—");
        if (tColor.isValid())
        {
          tCell->setIcon(Studio::sphere(tColor));
          tCell->setText(tColor.name().toUpper());
        }
        if (tMix >= 0)
          tCell->setToolTip(originalMixTip(tId));
        tTable.setItem(i,tColumn++,tCell);
      }
      QStringList tWhere;
      if (mProject.objectTools.contains(tId))
        tWhere << "Object";
      if (mProject.volumeTools.contains(tId))
        tWhere << "Part";
      if (mProject.paintTools.contains(tId))
        tWhere << "Paint";
      if (mProject.featureTools.contains(tId))
        tWhere << "Settings";
      if (mProject.mixInputs.contains(tId))
        tWhere << "ColorMix";
      const QString tText = tWhere.isEmpty() ? QString("Unused") : tWhere.join(", ");
      QTableWidgetItem *tUsage = new QTableWidgetItem(tText);
      tUsage->setToolTip(tText);
      tTable.setItem(i,4,tUsage);
    }
    tTable.resizeColumnsToContents();
    tTable.setColumnWidth(0,qMax(70,tTable.columnWidth(0)+12));
    for (int i = 1; i <= 3; ++i)
      tTable.setColumnWidth(i,qMax(125,tTable.columnWidth(i)));
    tLayout.addWidget(&tTable);
    QDialogButtonBox tButtons(QDialogButtonBox::Close);
    connect(&tButtons,&QDialogButtonBox::rejected,&tDialog,&QDialog::reject);
    tLayout.addWidget(&tButtons);
    tDialog.resize(790,qBound(260,180+36*tTable.rowCount(),580));
    tDialog.exec();
  }
  int mKnownColors = 0;

  /** The file palette is immutable. A restored plate draft can differ from it. */
  void restoreAuthorColors()
  {
    cancelAssignment();
    const int tChanged = mComparison->restoreAuthorColors(mProject.colors);
    QString tMessage = tChanged
        ? QString("Restored author colors. Printer tools and assignments are unchanged.")
        : QString("Already using all available author colors.");
    const int tMissing = activeSourceTools.size() - mKnownColors;
    if (tMissing)
      tMessage += QString(" Kept %1 without a file color.").arg(tMissing);
    statusLabel->setText(tMessage);
  }

  QPushButton *mMixButton = nullptr;
  QScrollArea *mMixStrip = nullptr;
  QList<QPushButton *> mMixButtons;

  void editMixes()
  {
    MixDialog tDialog(this,rack(),mComparison->mixes());
    if (tDialog.exec() == QDialog::Accepted)
    {
      if (tDialog.recipes().size() < mComparison->mixes().size() &&
          QMessageBox::question(this,"Remove virtual extruders?",
              "Mappings to removed recipes will be cleared. Affected parts will follow their source. Continue?")
              != QMessageBox::Yes)
        return;
      cancelAssignment();
      mComparison->changeMixes(tDialog.recipes());
    }
  }

  QString originalMixTip(int aTool) const
  {
    const int tIndex = ColorMix::indexOf(mProject.mixes,aTool);
    if (tIndex < 0)
      return QString();
    return Studio::mixTip(mProject.mixes.at(tIndex).toObject(),mProject.colors,
                          tIndex+1,aTool,mProject.colors.value(aTool),true);
  }

  void refreshMixButtons(const Palette &aColors)
  {
    mMixButton->setEnabled(!mProject.path.isEmpty() && mToolCount >= 2);
    mMixButton->setText(mComparison->mixes().isEmpty() ? "+ ColorMix" : "Edit ColorMix");
    mMixButtons.clear();
    QWidget *tRow = new QWidget;
    QHBoxLayout *tLayout = new QHBoxLayout(tRow);
    tRow->setObjectName("strip");
    tLayout->setContentsMargins(0,0,0,0);
    tLayout->setSizeConstraint(QLayout::SetMinimumSize);
    tLayout->addWidget(new QLabel("Virtual"));
    for (int i = mToolCount+1; i <= aColors.size(); ++i)
    {
      QPushButton *tButton = new QPushButton(Studio::sphere(aColors.value(i)),
                                              QString("V%1  %2").arg(i-mToolCount).arg(Studio::colorName(aColors.value(i))));
      tButton->setIconSize(QSize(26,26));
      tButton->setCheckable(true);
      tButton->setProperty("number",i);
      tButton->setProperty("printer",true);
      tButton->setToolTip(Studio::mixTip(mComparison->mixes().at(i-mToolCount-1).toObject(),
                                        aColors,i-mToolCount,i,aColors.value(i)));
      tButton->setAccessibleDescription(tButton->toolTip());
      connect(tButton,&QPushButton::clicked,this,&MainWindow::chooseTool);
      tLayout->addWidget(tButton);
      mMixButtons.append(tButton);
    }
    tLayout->addStretch();
    mMixStrip->setWidget(tRow);
    tRow->setAutoFillBackground(false);
    mMixStrip->setVisible(!mMixButtons.isEmpty());
  }

  PrinterButton *mTarget = nullptr;

  QString originalPrinter() const
  {
    if (mProject.path.isEmpty())
      return "Use the printer from each 3MF";
    if (!mProject.printerId.isEmpty())
      return mProject.printerId;
    return mProject.printerModel.isEmpty() ? "Unspecified" :
        (mProject.printerModel + " " + mProject.printerVariant).trimmed();
  }

  QString displayedPreset() const
  {
    const QString tTarget = mComparison->profiles().outputTarget();
    return tTarget.isEmpty() ? PrinterTarget::originalPreset(mProject) : tTarget;
  }

  void refreshPrinterTarget()
  {
    const QString tName = mComparison->profiles().outputTarget();
    mTarget->setPrinter(true,tName.isEmpty() ? originalPrinter() : tName,
                        displayedPreset(),tName.isEmpty());
  }

  void chooseTarget()
  {
    PrinterProfiles tProfiles = mComparison->profiles();
    const QString tPreset = displayedPreset();
    // A model match can identify the photo without identifying the nozzle.
    const bool tUnknownVariant = tProfiles.outputTarget().isEmpty() && !tPreset.isEmpty() &&
        tPreset.compare(mProject.printerId.trimmed(),Qt::CaseInsensitive) != 0 &&
        PrinterTarget::settings(tPreset).value("printer_variant").toString().compare(
            mProject.printerVariant,Qt::CaseInsensitive) != 0;
    TargetPicker tPicker(this,originalPrinter(),tPreset,tUnknownVariant);
    if (tPicker.exec() != QDialog::Accepted || tPicker.selection() == tProfiles.outputTarget())
      return;
    const QString tSelected = tPicker.selection();
    const int tCount = PrinterTarget::count(tSelected);
    if (tCount && tCount != mToolCount)
    {
      QString tMessage = QString("This target uses %1 physical slots. Create a separate rack using "
          "your current colors? Your existing printer profile will be retained.").arg(tCount);
      if (tCount < mToolCount)
        tMessage += "\n\nAssignments to unavailable slots will be cleared. Incompatible ColorMix "
                    "recipes and their assignments will also be removed.";
      if (QMessageBox::question(this,"Change printer tool count",tMessage,
          QMessageBox::Yes | QMessageBox::Cancel,QMessageBox::Cancel) != QMessageBox::Yes)
        return;
      PrinterProfile tRack = tProfiles.printers.at(tProfiles.active);
      tRack.count = tCount;
      tRack.preset = "custom";
      const QString tBase = tSelected.left(54);
      tRack.name = tBase;
      for (int i = 2; tProfiles.contains(tRack.name); ++i)
        tRack.name = tBase + QString(" (%1)").arg(i);
      tProfiles.active = tProfiles.printers.size();
      tProfiles.printers.append(tRack);
    }
    tProfiles.printers[tProfiles.active].targetId = tSelected;
    mComparison->configureProfiles(mComparison->sourceColors(),tProfiles);
  }

  void editSetup()
  {
    ColorSetup tDialog(this, mComparison->sourceColors(), mProject.colors,
                       mComparison->profiles(), mComparison->mapping(), mComparison->edits());
    if (tDialog.exec() == QDialog::Accepted)
    {
      PrinterProfiles tProfiles = tDialog.profiles();
      // Colors & tools can edit several profiles before Apply.
      QStringList tIncompatible;
      for (PrinterProfile &tProfile : tProfiles.printers)
      {
        if (!tProfile.targetId.isEmpty() && PrinterTarget::count(tProfile.targetId) != tProfile.count)
        {
          tIncompatible.append(tProfile.name);
          tProfile.targetId.clear();
        }
      }
      if (!tIncompatible.isEmpty() &&
          QMessageBox::question(this,"Reset incompatible printer targets",
              "The new tool counts no longer match the saved printers. Reset these profiles "
              "to Keep original?\n\n" + tIncompatible.join("\n"),
              QMessageBox::Yes | QMessageBox::Cancel,QMessageBox::Cancel) != QMessageBox::Yes)
        return;
      if (!ColorMix::valid(mComparison->mixes(),tProfiles.printers.at(tProfiles.active).count) &&
          QMessageBox::question(this,"Unavailable ColorMix tools",
              "This profile cannot use all recipe components. Clear the recipes and their assignments?")
              != QMessageBox::Yes)
        return;
      mComparison->configureProfiles(tDialog.sources(),tProfiles);
    }
  }

  /** Restore the dropdown without triggering another match during undo or redo. */
  void syncMatchMode()
  {
    const QSignalBlocker tBlock(mMatchMode);
    mMatchMode->setCurrentIndex(mMatchMode->findData(int(mComparison->matchMode())));
  }

  void syncSetup()
  {
    syncMatchMode();
    const Palette &tActive = mComparison->printerColors();
    mToolCount = tActive.size();
    const PrinterProfiles &tProfiles = mComparison->profiles();
    const Palette &tColors = tProfiles.printers.at(tProfiles.active).colors;
    syncProfileList();
    refreshPrinterTarget();
    updatePrompt();
    for (ToolSlot &tTool : printerTools)
    {
      bool tEnabled = tTool.number <= mToolCount;
      tTool.slotLabel->parentWidget()->setVisible(tEnabled);
      if (tTool.color != tColors.value(tTool.number))
      {
        tTool.color = tColors.value(tTool.number);
        updateButtonAppearance(tTool, true);
      }
    }
    for (ToolSlot &tSource : sourceTools)
    {
      tSource.color = mComparison->sourceColors().value(tSource.number);
      updateButtonAppearance(tSource, false);
    }
    savePrinterRack();
    refreshTargetDropdowns();
    statusLabel->setText(mComparison->mapping().values().contains(0)
        ? "Choose new destinations for unassigned sources or use Auto-match."
        : "Colors and tools updated. Use Auto-match to recalculate assignments.");
  }

  bool eventFilter(QObject *object, QEvent *event) override
  {
    if (object == mProfile && event->type() == QEvent::Wheel && !mProfile->hasFocus())
    {
      event->ignore();
      return true;
    }
    if (object == mComparison && event->type() == QEvent::ToolTip)
    {
      QHelpEvent *tHelp = static_cast<QHelpEvent *>(event);
      const int tMapped = mComparison->visibleFace(tHelp->pos(),true);
      QString tTip;
      if (tMapped >= 0)
      {
        const int tIndex = mComparison->destination(tMapped)-mToolCount-1;
        if (tIndex >= 0 && tIndex < mMixButtons.size())
          tTip = mMixButtons.at(tIndex)->toolTip();
      }
      else
      {
        const int tSource = mComparison->visibleFace(tHelp->pos(),false);
        if (tSource >= 0 && tSource < mProject.scene.faces.size())
          tTip = originalMixTip(mProject.scene.faces.at(tSource).tool);
      }
      if (!tTip.isEmpty())
      {
        QToolTip::showText(tHelp->globalPos(),tTip,mComparison);
        return true;
      }
    }
    if (object == mComparison && event->type() == QEvent::Resize)
    {
      mLink->move(mComparison->width()/2-20,mComparison->height()/2-20);
      mNav->adjustSize();
      mNav->move((mComparison->width()-mNav->width())/2, mComparison->height()-mNav->height()-9);
    }
    return QWidget::eventFilter(object, event);
  }

  void updateButtonAppearance(ToolSlot &slot, bool printer)
  {
    QString hex = slot.color.isValid() ? slot.color.name().toUpper() : "Set color";
    slot.colorBtn->setToolTip(QString("Edit tool %1 color (%2)").arg(slot.number).arg(hex));
    slot.colorBtn->setAccessibleName(slot.colorBtn->toolTip());
    const bool tSuggested = !printer && slot.color.isValid() &&
        mProject.suggestedColors.value(slot.number) == slot.color;
    const QString tName = tSuggested ? QString("Suggested") : Studio::colorName(slot.color);
    slot.slotLabel->setText(printer ? QString("T%1  %2").arg(slot.number).arg(tName) : tName);
    slot.slotLabel->setAccessibleName(QString(printer ? "Printer T%1 %2" : "Source %1 %2")
                                     .arg(slot.number).arg(tName));
    if (printer)
      slot.slotLabel->setIcon(Studio::spool(slot.color));
    else
    {
      QPushButton *tSwatch = static_cast<Studio::SourceButton *>(slot.slotLabel)->swatch();
      tSwatch->setIcon(Studio::sphere(slot.color));
      tSwatch->setToolTip(tSuggested
          ? QString("No recorded color for tool %1. Click to replace the suggested %2.").arg(slot.number).arg(hex)
          : QString("Edit source %1 color (%2)").arg(slot.number).arg(hex));
      const QString tRecipe = originalMixTip(slot.number);
      if (!tRecipe.isEmpty())
      {
        tSwatch->setToolTip(tRecipe + "\n" + tSwatch->toolTip());
        slot.colorBtn->setToolTip(tSwatch->toolTip());
      }
      tSwatch->setAccessibleName(tSwatch->toolTip());
    }
  }

  /** Build rows only for referenced tools. A separate scrollbar keeps the
   * printer buttons available while scrolling a long list of sources. */
  void setVisibleSourceTools(const QSet<int> &usedToolNumbers)
  {
    activeSourceTools = usedToolNumbers;
    mKnownColors = 0;
    for (int tId : usedToolNumbers)
      if (mProject.colors.value(tId).isValid())
        ++mKnownColors;
    mFileColors->setVisible(!mProject.path.isEmpty());
    mAuthorColors->setEnabled(mKnownColors > 0);
    mAuthorColors->setToolTip(usedToolNumbers.isEmpty() ? QString("Open a 3MF project first.")
        : !mKnownColors ? QString("No source colors were found in this file.")
        : QString("Restore %1 of %2 source colors from this 3MF. Keep any colors missing "
                  "from the file. Printer colors and assignments stay unchanged.")
              .arg(mKnownColors).arg(usedToolNumbers.size()));
    sourceTools.clear();
    mSourceRows.clear();
    emptyPlaceholderLabel->setVisible(usedToolNumbers.isEmpty());
    mSourceScroll->setVisible(!usedToolNumbers.isEmpty());
    QWidget *tRows = new QWidget;
    tRows->setObjectName("strip");
    QVBoxLayout *mapGrid = new QVBoxLayout(tRows);
    mapGrid->setSpacing(2);
    mapGrid->setContentsMargins(0,0,0,0);
    const Palette tPreview = mProject.previewColors();
    QList<int> tIds = usedToolNumbers.values();
    std::sort(tIds.begin(), tIds.end());
    for (int i = 0; i < tIds.size(); ++i)
    {
      const int tId = tIds.at(i);
      mSourceRows.insert(tId, i);
      sourceTools.append(ToolSlot(tId, QString(), tPreview.value(tId)));
      QPushButton *srcLbl = toolButton(tId, false);
      const QColor tFileColor = mProject.colors.value(tId);
      srcLbl->setToolTip(tFileColor.isValid()
          ? QString("Author color · %1 %2").arg(Studio::colorName(tFileColor),
                                               tFileColor.name().toUpper())
          : QString("No color recorded for this source in the 3MF."));

      const int tMix = ColorMix::indexOf(mProject.mixes,tId);
      if (tMix >= 0)
      {
        srcLbl->setProperty("virtualName",QString("V%1").arg(tMix+1));
        srcLbl->setToolTip(originalMixTip(tId));
      }
      QPushButton *srcColorBtn = editButton();
      connect(static_cast<Studio::SourceButton *>(srcLbl)->swatch(), &QPushButton::clicked,
              srcColorBtn, &QPushButton::click);
      QLabel *arrowLbl = new QLabel("→", this);
      arrowLbl->setAlignment(Qt::AlignCenter);

      QComboBox *combo = new Studio::Destination(this);
      srcLbl->setMinimumWidth(152);
      srcLbl->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
      combo->setMinimumWidth(170);
      combo->setIconSize(QSize(30,30));
      combo->setAccessibleName(QString("Printer tool for source %1").arg(tId));
      combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);

      sourceTools[i].slotLabel = srcLbl;
      sourceTools[i].colorBtn = srcColorBtn;
      sourceTools[i].arrowLabel = arrowLbl;
      sourceTools[i].targetCombo = combo;
      combo->setProperty("sourceNumber", tId);
      connect(combo, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
              &MainWindow::selectionChanged);

      QFrame *card = new QFrame;
      card->setObjectName("card");
      card->setMinimumHeight(56);
      card->setMaximumHeight(80);
      QHBoxLayout *row = new QHBoxLayout(card);
      row->setContentsMargins(7,3,7,3);
      row->setSpacing(4);
      row->addWidget(srcLbl,1);
      row->addWidget(srcColorBtn);
      arrowLbl->setFixedWidth(32);
      arrowLbl->setStyleSheet("font-size:22px;");
      row->addWidget(arrowLbl);
      row->addWidget(combo,1);
      mapGrid->addWidget(card,1);
      updateButtonAppearance(sourceTools[i], false);
      srcColorBtn->setProperty("row", i);
      connect(srcColorBtn, &QPushButton::clicked, this, &MainWindow::editSource);
    }
    mapGrid->setAlignment(Qt::AlignTop);
    mapGrid->setSizeConstraint(QLayout::SetMinimumSize);
    mSourceScroll->setWidget(tRows);
    tRows->setAutoFillBackground(false);
  }

  void savePrinterRack()
  {
    QSettings settings("Salt City Software", MAPPER_APP_NAME);
    if (!mComparison->profiles().save(settings))
      QMessageBox::warning(this, "Printer profiles",
                           "Could not save printer profiles. Changes are in memory only.");
  }

  void refreshTargetDropdowns(bool resetToIdentity = false)
  {
    const Palette tChoices = ColorMix::destinations(rack(),mComparison->mixes());
    refreshMixButtons(tChoices);
    Mapping tInitial;
    if (resetToIdentity)
    {
      Palette tSources;
      for (const ToolSlot &tSource : sourceTools)
        tSources[tSource.number] = tSource.color;
      tInitial = Comparison::initialMapping(mProject,tSources,rack(),mComparison->mixes());
    }
    // Share the painted icons and color names between all the dropdowns.
    QList<QIcon> tIcons;
    QStringList tLabels;
    for (int i = 0; i < mToolCount; ++i)
    {
      const ToolSlot &tTool = printerTools.at(i);
      tIcons.append(Studio::sphere(tTool.color));
      tLabels.append(QString("T%1  %2").arg(tTool.number).arg(Studio::colorName(tTool.color)));
    }
    for (int i = mToolCount+1; i <= tChoices.size(); ++i)
    {
      tIcons.append(Studio::sphere(tChoices.value(i)));
      tLabels.append(QString("V%1  %2").arg(i-mToolCount).arg(Studio::colorName(tChoices.value(i))));
    }
    for (int row = 0; row < sourceTools.size(); ++row)
    {
      QComboBox *combo = sourceTools[row].targetCombo;
      const ToolSlot &tSource = sourceTools.at(row);
      const int tTarget = resetToIdentity ? tInitial.value(tSource.number) : combo->currentIndex()+1;
      QSignalBlocker tGuard(combo);
      combo->clear();
      for (int i = 0; i < tChoices.size(); ++i)
      {
        combo->addItem(tIcons.at(i),tLabels.at(i),i < mToolCount ? printerTools.at(i).code : QString());
        combo->setItemData(i,i < mToolCount ? tChoices.value(i+1).name().toUpper()
                                            : mMixButtons.at(i-mToolCount)->toolTip(),Qt::ToolTipRole);
      }

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
      combo->setPlaceholderText("Choose tool");
#endif
      combo->setCurrentIndex(tTarget - 1);
    }
  }

  /** Apply a color edit, undo or redo to the controls and persistent spool rack.
   * refreshTargetDropdowns blocks combo signals and preserves the tool numbers. */
  void syncSwatch(int aTool, bool aPrinter, const QColor &aColor)
  {
    ToolSlot &tSlot = aPrinter ? printerTools[aTool - 1] : sourceTools[mSourceRows.value(aTool)];
    tSlot.color = aColor;
    updateButtonAppearance(tSlot, aPrinter);
    if (aPrinter)
    {
      savePrinterRack();
      refreshTargetDropdowns(false);
    }
    updatePrompt();
    statusLabel->setText("Color updated. Current assignments are unchanged.");
  }

  void editSwatch(int aIndex, bool aPrinter)
  {
    const ToolSlot &tSlot = (aPrinter ? printerTools : sourceTools).at(aIndex);
    const int tTool = tSlot.number;
    const QString tTitle =
        aPrinter ? "Select filament color for printer tool %1" : "Set source color for 3MF tool %1";
    const QColor tColor =
        QColorDialog::getColor(tSlot.color.isValid() ? tSlot.color : QColor(Qt::white), this,
                               tTitle.arg(tTool), QColorDialog::DontUseNativeDialog);
    if (tColor.isValid())
    {
      cancelAssignment();
      mComparison->changeColor(tTool, aPrinter, tColor);
    }
  }
  void editPrinter() { editSwatch(sender()->property("row").toInt(), true); }
  void editSource() { editSwatch(sender()->property("row").toInt(), false); }

  QPushButton *mClear = nullptr;
  /** Keep tool selection separate from editing the adjacent swatch. */
  QPushButton *toolButton(int aNumber, bool aPrinter)
  {
    QPushButton *tButton = nullptr;
    if (aPrinter)
      tButton = new Studio::SpoolButton(this);
    else
      tButton = new Studio::SourceButton(this);
    tButton->setProperty("number", aNumber);
    tButton->setProperty("printer", aPrinter);
    tButton->setCursor(Qt::PointingHandCursor);
    tButton->setToolTip(aPrinter ? "Highlight all sources using this printer tool"
                                 : "Highlight this source tool in both models");
    tButton->setAccessibleName(QString(aPrinter ? "Printer T%1" : "Source %1").arg(aNumber));
    tButton->setCheckable(true);
    connect(tButton, &QPushButton::clicked, this, &MainWindow::chooseTool);
    return tButton;
  }

  QLabel *mPrinterGroup = nullptr;
  int mPendingSource = 0;
  QPushButton *mPartOnly = nullptr;
  QPushButton *mResetParts = nullptr;
  void linkedPart()
  {
    QMessageBox::information(this, "Shared mesh",
                             "This mesh has linked copies. Make the copies independent in the "
                             "slicer before editing one part.");
  }

  /** Clear any pending click and show the full preview after a history step.
   * The part being restored may differ from the current selection. */
  void undoEdit()
  {
    QUndoStack &tHistory = mComparison->history();
    if (tHistory.canUndo())
    {
      const QString tAction = tHistory.undoText();
      tHistory.undo();
      clearSelection();
      statusLabel->setText("Undid " + tAction + ".");
    }
  }
  void redoEdit()
  {
    QUndoStack &tHistory = mComparison->history();
    if (tHistory.canRedo())
    {
      const QString tAction = tHistory.redoText();
      tHistory.redo();
      clearSelection();
      statusLabel->setText("Redid " + tAction + ".");
    }
  }
  void resetParts()
  {
    mComparison->clearParts();
    statusLabel->setText(
        "Part assignments cleared. All surfaces now follow the source dropdowns.");
  }

  /** Arm one spool assignment from Original or a whole-tool row. */
  void beginAssignment(int aSource)
  {
    if (activeSourceTools.contains(aSource))
    {
      mPendingSource = aSource;
      const bool tLocal = mComparison->hasPart();
      showSelection(aSource, false);
      updatePrompt();
      for (const ToolSlot &tTool : printerTools)
      {
        tTool.slotLabel->setToolTip(
            tLocal ? QString("Assign only the highlighted part to tool %1").arg(tTool.number)
                   : QString("Map all of source %1 to printer tool %2")
                         .arg(aSource)
                         .arg(tTool.number));
      }
      if (tLocal && !mTools->isHidden())
        statusLabel->setText(
            "Only the highlighted region will change. Choose a printer tool or press Esc.");
      else if (mTools->isHidden())
        statusLabel->setText(
            QString("Source %1 selected. Use the expand button again to show the spools.")
                .arg(aSource));
      else
        statusLabel->setText(QString("Source %1 selected. Choose a spool "
                                     "to map all its surfaces, or press Esc to cancel.")
                                 .arg(aSource));
    }
  }

  void cancelAssignment()
  {
    if (mPendingSource)
    {
      mPendingSource = 0;
      updatePrompt();
      for (const ToolSlot &tTool : printerTools)
      {
        tTool.slotLabel->setToolTip("Highlight all sources using this printer tool");
      }
      statusLabel->setText("Click a surface in Original to map its source tool.");
    }
  }

  void selectionPicked(int aNumber, bool aPrinter)
  {
    cancelAssignment();
    showSelection(aNumber, aPrinter);
  }

  void chooseTool()
  {
    int tNumber = sender()->property("number").toInt();
    bool tPrinter = sender()->property("printer").toBool();
    if (tPrinter && mPendingSource)
    {
      const int tSource = mPendingSource;
      cancelAssignment();
      if (mComparison->hasPart())
      {
        mComparison->assignPart(tNumber);
        showSelection(tSource, false);
        statusLabel->setText(
            QString("Highlighted part assigned to T%1. Source dropdowns remain the defaults.")
                .arg(tNumber));
        return;
      }
      // Explicit part edits take priority over the source defaults.
      mapSource(tSource, tNumber);
      mComparison->selectTool(tNumber, true);
      statusLabel->setText(QString("Source %1 mapped to printer tool %2. Click another surface "
                                   "in Original to continue.")
                               .arg(tSource)
                               .arg(tNumber));
    }
    else if (mComparison->selectedTool() == tNumber &&
             mComparison->printerSelection() == tPrinter)
      clearSelection();
    else
    {
      mComparison->selectTool(tNumber, tPrinter);
      if (!tPrinter && !mPartOnly->isChecked())
        beginAssignment(tNumber);
    }
  }

  void clearSelection()
  {
    if (mBusy)
      cancelOperation();
    else
      mComparison->selectTool(0, false);
  }

  /** Link both sides without changing the keyboard selection. */
  void markButton(QPushButton *aButton, bool aSelected, bool aLinked)
  {
    aButton->setChecked(aSelected);
    if (aButton->property("printer").toBool())
    {
      aButton->setProperty("linked",aLinked);
      aButton->update();
    }
    else
    {
      QWidget *tFrame = aButton->parentWidget();
      const QString tStyle = aSelected || aLinked
          ? "#card {border:2px solid #ff7915; border-radius:8px; background:#412815;}" : QString();
      if (tFrame->styleSheet() != tStyle)
        tFrame->setStyleSheet(tStyle);
    }
  }

  void showSelection(int aNumber, bool aPrinter)
  {
    const Mapping &map = mComparison->mapping();
    updatePrompt();
    int assigned = map.size() - map.values().count(0);
    mCount->setText(map.isEmpty() ? QString() : QString("<b>%1%2 of %3 mapped</b>")
        .arg(assigned == map.size() ? "<font color='#65d24b'>●</font> &nbsp;" : "")
        .arg(assigned).arg(map.size()));
    mClear->setEnabled(aNumber != 0);
    QSet<int> tDestinations;
    if (aNumber && !aPrinter)
      tDestinations = mComparison->hasPart() ? QSet<int>{mComparison->partTarget()}
                                             : mComparison->targetsFor(aNumber);
    for (const ToolSlot &tSource : sourceTools)
    {
      bool tLinked = aPrinter && mComparison->targetsFor(tSource.number).contains(aNumber);
      markButton(tSource.slotLabel, !aPrinter && tSource.number == aNumber, tLinked);
    }
    for (const ToolSlot &tPrinter : printerTools)
      markButton(tPrinter.slotLabel, aPrinter && tPrinter.number == aNumber,
                 tDestinations.contains(tPrinter.number));
    for (QPushButton *tButton : mMixButtons)
    {
      const int tId = tButton->property("number").toInt();
      const bool tActive = (aPrinter && tId == aNumber) || tDestinations.contains(tId);
      tButton->setChecked(tActive);
      if (tActive)
        mMixStrip->ensureWidgetVisible(tButton,4,0);
    }
    if (aNumber && mTools->isVisible())
    {
      if (aPrinter && aNumber <= mToolCount)
        mRackScroll->ensureWidgetVisible(printerTools.at(aNumber - 1).slotLabel, 4, 6);
      else if (!aPrinter && mSourceRows.contains(aNumber))
      {
        const int tTarget = mComparison->hasPart() ? mComparison->partTarget() : map.value(aNumber);
        if (tTarget > 0 && tTarget <= mToolCount)
          mRackScroll->ensureWidgetVisible(printerTools.at(tTarget-1).slotLabel,4,6);
        mSourceScroll->ensureWidgetVisible(sourceTools.at(mSourceRows.value(aNumber)).slotLabel->parentWidget(),
                                           4, 6);
      }
    }
  }

  Comparison *mComparison = nullptr;
  QPushButton *mExpand = nullptr;
  QScrollArea *mTools = nullptr;
  QSplitter *mSplitter = nullptr;
  QList<int> mNormalSizes;
  void expandPreview(bool aExpanded)
  {
    if (aExpanded)
      mNormalSizes = mSplitter->sizes();
    mTools->setHidden(aExpanded);
    if (!aExpanded && !mNormalSizes.isEmpty())
      mSplitter->setSizes(mNormalSizes);
    if (mPendingSource)
      beginAssignment(mPendingSource);
    mExpand->setToolTip(aExpanded ? "Show tools" : "Enlarge preview");
  }
  /** Restore all controls without recording a second command for each row. */
  void syncDropdowns()
  {
    const Mapping &tMap = mComparison->mapping();
    for (int i : activeSourceTools)
    {
      QComboBox *tCombo = sourceTools.at(mSourceRows.value(i)).targetCombo;
      QSignalBlocker tBlock(tCombo);
      tCombo->setCurrentIndex(tMap.value(i) - 1);
    }
    showSelection(mComparison->selectedTool(), mComparison->printerSelection());
  }

  /** Whole-tool clicks and dropdowns share the same history path. The
   * comparison still holds the old value when currentIndexChanged fires. */
  void mapSource(int aSource, int aTarget)
  {
    if (activeSourceTools.contains(aSource) && aTarget >= 1 && aTarget <= mToolCount + mComparison->mixes().size())
    {
      Mapping tNext = mComparison->mapping();
      tNext[aSource] = aTarget;
      mComparison->changeMapping(
          tNext, QString("assignment of source %1 to T%2").arg(aSource).arg(aTarget));
    }
  }

  void selectionChanged(int aIndex)
  {
    cancelAssignment();
    mapSource(sender()->property("sourceNumber").toInt(), aIndex + 1);
    statusLabel->setText("Preview updated. Review the mapped colors before saving.");
  }

  /** Initialize a project or refresh swatches without adding a history entry. */
  void updatePreview()
  {
    Palette tSource;
    Mapping tMap;
    for (int i : activeSourceTools)
    {
      tSource[i] = sourceTools.at(mSourceRows.value(i)).color;
      tMap[i] = sourceTools.at(mSourceRows.value(i)).targetCombo->currentIndex() + 1;
    }
    mComparison->setColors(tSource, rack(), tMap);
    showSelection(mComparison->selectedTool(), mComparison->printerSelection());
  }
  Project mProject;
  Palette rack() const
  {
    Palette tRack;
    for (int i = 0; i < mToolCount; ++i)
      tRack[i+1] = printerTools.at(i).color;
    return tRack;
  }
  void resetMapping()
  {
    cancelAssignment();
    try
    {
      const bool tChanged = mComparison->resetMapping(mProject);
      statusLabel->setText(tChanged ? "Restored opening colors and mapping for this plate. Undo restores your edits."
                                    : "This plate already uses its default mapping.");
    }
    catch (const std::exception &e)
    {
      QMessageBox::warning(this,"Reset mapping",QString::fromUtf8(e.what()));
    }
  }

  void matchModeChanged()
  {
    if (mBusy || mProject.path.isEmpty())
      return;
    cancelAssignment();
    runMatch(true);
  }

  void autoMatchClosestColors()
  {
    cancelAssignment();
    runMatch(false);
  }

  void runMatch(bool aReset)
  {
    Palette tSource;
    for (int i : activeSourceTools)
      tSource[i] = sourceTools.at(mSourceRows.value(i)).color;
    try
    {
      const ColorMix::Mode tMode = static_cast<ColorMix::Mode>(mMatchMode->currentData().toInt());
      if (!aReset && tMode == ColorMix::Mode::Physical)
      {
        bool tCustom = false;
        for (const QJsonValue &tRecipe : mComparison->mixes())
          tCustom |= !tRecipe.toObject().contains("id");
        for (int tTarget : mComparison->edits())
          tCustom |= tTarget > mToolCount;
        if (tCustom && QMessageBox::question(this,"Use physical colors only?",
              "This removes custom blends and resets virtual part assignments to their source mapping. "
              "You can undo this change. Continue?",QMessageBox::Yes | QMessageBox::No,
              QMessageBox::No) != QMessageBox::Yes)
          return;
      }
      if (aReset)
        mComparison->resetAndMatch(mProject,tMode);
      else
        mComparison->autoMatch(mProject,tSource,tMode);
      QSet<int> tVirtual;
      for (int tTarget : mComparison->mapping())
        if (tTarget > mToolCount)
          tVirtual.insert(tTarget);
      statusLabel->setText(tVirtual.isEmpty()
          ? "Matched to physical spools. Review the dropdowns before saving."
          : QString("Matched %1 source colors using %2 virtual tools. Review blends in Edit ColorMix.")
              .arg(tSource.size()).arg(tVirtual.size()));
    }
    catch (const std::exception &e)
    {
      syncMatchMode();
      QMessageBox::warning(this, "Color matching", QString::fromUtf8(e.what()));
    }
  }
  /** A saved folder may have been moved or its drive disconnected. */
  QString dialogDirectory(const QString &aKey) const
  {
    QSettings tSettings("Salt City Software", MAPPER_APP_NAME);
    const QString tSaved = tSettings.value(aKey).toString();
    const QString tProject =
        mProject.path.isEmpty() ? QString() : QFileInfo(mProject.path).absolutePath();
    QString tPath = QDir::homePath();
    for (const QString &tCandidate : {tSaved, tProject})
    {
      const QFileInfo tFolder(tCandidate);
      if (!tCandidate.isEmpty() && tFolder.isDir() && tFolder.isReadable())
      {
        tPath = tCandidate;
        break;
      }
    }
    return tPath;
  }

  /** Update only the dialog whose operation completed successfully. */
  static void rememberDirectory(const QString &aKey, const QString &aFile)
  {
    QSettings tSettings("Salt City Software", MAPPER_APP_NAME);
    tSettings.setValue(aKey, QFileInfo(aFile).absolutePath());
  }

  void browseInputFile()
  {
    QFileDialog tDialog(this);
    tDialog.setOption(QFileDialog::DontUseNativeDialog, true);
    tDialog.setWindowTitle("Open 3MF project or model");
    tDialog.setAcceptMode(QFileDialog::AcceptOpen);
    tDialog.setFileMode(QFileDialog::ExistingFile);
    filterProjectFiles(tDialog);
    tDialog.setDirectory(dialogDirectory("dialogs/openDirectory"));
    if (tDialog.exec() == QDialog::Accepted && !tDialog.selectedFiles().isEmpty())
    {
      const QString tPath = tDialog.selectedFiles().first();
      if (tPath.endsWith(".3mf", Qt::CaseInsensitive))
        openProject(tPath, true);
      else
        QMessageBox::information(this, "Open 3MF", "Choose a file with the .3mf extension.");
    }
  }

  static QString droppedProject(const QMimeData *aData)
  {
    QString tPath;
    const QList<QUrl> tUrls = aData->urls();
    if (tUrls.size() == 1 && tUrls.first().isLocalFile())
    {
      const QString tFile = tUrls.first().toLocalFile();
      if (tFile.endsWith(".3mf", Qt::CaseInsensitive) && QFileInfo(tFile).isFile())
        tPath = tFile;
    }
    return tPath;
  }

protected:
  void closeEvent(QCloseEvent *aEvent) override
  {
    saveWindowLayout();
    QWidget::closeEvent(aEvent);
  }

  void dragEnterEvent(QDragEnterEvent *aEvent) override
  {
    if (!droppedProject(aEvent->mimeData()).isEmpty())
      aEvent->acceptProposedAction();
  }
  void dropEvent(QDropEvent *aEvent) override
  {
    const QString tFile = droppedProject(aEvent->mimeData());
    if (!tFile.isEmpty())
    {
      aEvent->acceptProposedAction();
      openProject(tFile);
    }
  }

public:
  ~MainWindow() override
  {
    mWorker.requestInterruption();
    mWorker.wait();
  }

  void openProject(const QString &aName, bool aFromDialog = false)
  {
    if (!mBusy && !aName.isEmpty())
    {
      mSwitchingPlate = false;
      mExpectedDigest.clear();
      mOpenedFromDialog = aFromDialog;
      startOperation(aName, false);
      mWorker.begin(aName);
    }
  }

private:
  struct PlateDraft
  {
    Palette sources;
    Mapping map;
    PartEdits edits;
    QJsonArray mixes;
    int physical;
  };
  QMap<int,PlateDraft> mDrafts;
  QPushButton *mPlateButton = nullptr;
  bool mSwitchingPlate = false;
  QByteArray mExpectedDigest;

  void populatePlateMenu()
  {
    mPlateButton->setVisible(mProject.plates.size() > 1);
    QMenu *tMenu = mPlateButton->menu();
    tMenu->clear();
    if (mProject.plates.size() < 2)
      return;
    const QString tTitle = mProject.plates.value(mProject.plate);
    mPlateButton->setText(fontMetrics().elidedText(tTitle, Qt::ElideRight, 250).replace("&","&&"));
    mPlateButton->setToolTip(tTitle + " — switch build plate");
    for (int i : mProject.plates.keys())
    {
      QAction *tItem = tMenu->addAction(QString(mProject.plates.value(i)).replace("&","&&"));
      tItem->setData(i);
      tItem->setCheckable(true);
      tItem->setChecked(i == mProject.plate);
      tItem->setEnabled(i != mProject.plate);
    }
  }

  void loadPlate(const Project &aProject, int aPlate)
  {
    mExpectedDigest = aProject.digest;
    startOperation(aProject.path, false);
    mWorker.begin(aProject.path, Project(), Mapping(), Palette(), PartEdits(), aPlate);
  }

  void switchPlate(QAction *aAction)
  {
    const int tPlate = aAction->data().toInt();
    aAction->setChecked(tPlate == mProject.plate);
    if (mBusy || !mProject.plates.contains(tPlate) || tPlate == mProject.plate)
      return;
    mSwitchingPlate = true;
    mOpenedFromDialog = false;
    loadPlate(mProject,tPlate);
  }

  /** Keep drafts only for this open archive. Never carry leaf IDs to a
   * different file, even if its plate names or path happen to match. */
  bool prepareDraft(int aPlate, PlateDraft &aDraft)
  {
    if (!mSwitchingPlate)
    {
      mDrafts.clear();
      return true;
    }
    aDraft = mDrafts.value(aPlate);
    bool tRemoved = !ColorMix::valid(aDraft.mixes,mToolCount);
    if (tRemoved)
      aDraft.mixes = QJsonArray();
    for (int &tTool : aDraft.map)
    {
      if (tTool > aDraft.physical)
      {
        const int tVirtual = tTool-aDraft.physical;
        tTool = tVirtual <= aDraft.mixes.size() ? mToolCount+tVirtual : 0;
        continue;
      }
      if (tTool > mToolCount)
      {
        tRemoved = true;
        tTool = 0;
      }
    }
    PartEdits::iterator tIt = aDraft.edits.begin();
    while (tIt != aDraft.edits.end())
    {
      if (tIt.value() > aDraft.physical && !aDraft.mixes.isEmpty())
      {
        tIt.value() += mToolCount-aDraft.physical;
        ++tIt;
      }
      else if (tIt.value() > mToolCount || tIt.value() > aDraft.physical)
      {
        tIt = aDraft.edits.erase(tIt);
        tRemoved = true;
      }
      else
        ++tIt;
    }
    if (tRemoved && QMessageBox::question(this, "Printer has fewer slots",
        "This plate uses unavailable slots. Clear those mappings and return affected parts "
        "to their source assignments?", QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No) != QMessageBox::Yes)
      return false;
    mDrafts[mProject.plate] = PlateDraft{mComparison->sourceColors(),
                                        mComparison->mapping(),mComparison->edits(),
                                        mComparison->mixes(),mToolCount};
    return true;
  }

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

  void startOperation(const QString &aPath, bool aSaving)
  {
    mDismiss.stop();
    mSaving = aSaving;
    mCanceled = false;
    mStop->setEnabled(true);
    mStop->setText(aSaving ? "Cancel save" : "Cancel loading");
    mFileName = QFileInfo(aPath).fileName();
    mProgress->setAccessibleName(aSaving ? "Remapping and saving 3MF" : "Opening 3MF");
    setBusy(true);
    showProgress(0, aSaving ? "Copying and checking the original" : "Checking the project file");
  }

  void setBusy(bool aBusy)
  {
    mBusy = aBusy;
    setAcceptDrops(!aBusy);
    mBody->setEnabled(!aBusy);
    autoMatchBtn->setVisible(!aBusy);
    mResetMapping->setVisible(!aBusy);
    mMatchMode->setVisible(!aBusy);
    processBtn->setVisible(!aBusy);
    // Keep completion visible even when a small project takes less than one frame.
    if (aBusy)
      mProgress->show();
    else if (mProgress->value() == 100)
      mDismiss.start(1000);
    else
      mProgress->hide();
    mStop->setVisible(aBusy);
  }
  void showProgress(int aPercent, const QString &aStage)
  {
    if (mBusy && !mCanceled)
    {
      mProgress->setValue(aPercent);
      statusLabel->setText(QString("%1%  ·  %2  —  %3").arg(aPercent).arg(aStage, mFileName));
    }
  }
  void cancelOperation()
  {
    if (!mBusy || mCanceled || mWaitingForPreview)
      return;
    mCanceled = true;
    mStop->setEnabled(false);
    statusLabel->setText(mSaving ? "Canceling save…" : "Canceling load…");
    mWorker.requestInterruption();
  }
  void finishOperation()
  {
    mWorker.wait();
    Project tLoaded = mWorker.takeResult();
    QString tError = mWorker.error();
    if (mSaving)
    {
      // A cancellation request can arrive after the atomic commit. The
      // worker knows whether it actually stopped before replacing the file.
      if (mWorker.stopped())
        statusLabel->setText("Save canceled. The destination was left unchanged.");
      else if (!tError.isEmpty())
        statusLabel->setText("Could not save " + mFileName);
      else
      {
        rememberDirectory("dialogs/saveDirectory", mOutput);
        mProgress->setValue(100);
        statusLabel->setText(
            "Saved " + mOutput +
            " — verify the printer profile, materials and sliced preview in PrusaSlicer.");
      }
      setBusy(false);
      if (!tError.isEmpty())
        QMessageBox::critical(this, "Save failed", tError);
      return;
    }
    if (!mExpectedDigest.isEmpty() && !mCanceled && tError.isEmpty() &&
        tLoaded.digest != mExpectedDigest)
      tError = "The project changed on disk. Reopen it to update the plate list.";
    if (!mCanceled && tError.isEmpty() && tLoaded.needsPlate())
    {
      mProgress->hide();
      mStop->hide();
      statusLabel->setText("Choose a build plate.");
      const int tChoice = choosePlate(this,tLoaded);
      if (tChoice > 0 && !mCanceled)
      {
        loadPlate(tLoaded,tChoice);
        return;
      }
      mCanceled = true;
    }
    PlateDraft tDraft;
    if (!mCanceled && tError.isEmpty() && !prepareDraft(tLoaded.plate,tDraft))
      mCanceled = true;
    if (!mCanceled && tError.isEmpty())
    {
      // The worker has finished. Publish the rendering stage before the
      // GUI thread starts preparing the new scene and its first frame.
      mWaitingForPreview = true;
      mStop->setEnabled(false);
      showProgress(99, tLoaded.scene.faces.isEmpty() ? "Preparing preview notice"
                                                    : "Rendering original and mapped previews");
      mProgress->repaint();
      statusLabel->repaint();
      mProject = std::move(tLoaded);
      refreshPrinterTarget();
      populatePlateMenu();
      if (mOpenedFromDialog)
        rememberDirectory("dialogs/openDirectory", mProject.path);
      cancelAssignment();
      inputPathEdit->setText(QFileInfo(mProject.path).fileName());
      inputPathEdit->setToolTip(mProject.path);
      const QJsonArray tRecipes = mSwitchingPlate ? tDraft.mixes :
          ColorMix::fit(mProject,mProject.colors,rack(),mProject.mixes);
      mComparison->initializeMixes(ColorMix::valid(tRecipes,mToolCount) ? tRecipes : QJsonArray());
      setVisibleSourceTools(mProject.used);
      refreshTargetDropdowns(true);
      for (ToolSlot &tSlot : sourceTools)
      {
        if (!tDraft.map.contains(tSlot.number))
          continue;
        tSlot.color = tDraft.sources.value(tSlot.number);
        updateButtonAppearance(tSlot,false);
        QSignalBlocker tBlock(tSlot.targetCombo);
        tSlot.targetCombo->setCurrentIndex(tDraft.map.value(tSlot.number)-1);
      }
      mComparison->setScene(mProject.scene,tDraft.edits);
      updatePreview();
      return;
    }
    statusLabel->setText(mCanceled ? "Load canceled." : "Could not load " + mFileName);
    setBusy(false);
    if (!mCanceled && !tError.isEmpty())
      QMessageBox::warning(this, "Could not open project", tError);
  }

  /** Complete an open only after the new scene has reached both panes. */
  void finishPreview()
  {
    if (!mWaitingForPreview)
      return;
    mWaitingForPreview = false;
    QString tRenderer = tr("Renderer: CPU");
    if (mProject.scene.faces.isEmpty())
      tRenderer = tr("Preview unavailable");
#ifdef INDX_METAL
    else if (mComparison->usingGpu())
      tRenderer = tr("Renderer: Apple Metal");
#elif defined(INDX_D3D11)
    else if (mComparison->usingGpu())
      tRenderer = tr("Renderer: Direct3D 11");
#elif defined(INDX_OPENGL)
    else if (mComparison->usingGpu())
      tRenderer = tr("Renderer: OpenGL");
#endif
    mComparison->setToolTip(tRenderer + tr("\nDrag to rotate, scroll to zoom, Shift-drag to pan."));
    autoMatchBtn->setEnabled(true);
    mMatchMode->setEnabled(true);
    mResetMapping->setEnabled(true);
    processBtn->setEnabled(true);
    statusLabel->setText(!mProject.mixes.isEmpty() && mComparison->mixes().isEmpty()
                             ? "ColorMix needs more physical slots. Choose a compatible profile and reopen, or map the virtual sources manually."
                             : !mComparison->mixes().isEmpty()
                             ? "ColorMix is active. V tools use your loaded spool colors. Review the recipes before saving."
                             : mComparison->mapping().values().contains(0)
                             ? "Some source colors are unknown. Choose a printer tool for each "
                               "blank row before saving."
                             : !mProject.suggestedColors.isEmpty()
                             ? "Suggested colors fill missing file colors. Edit the swatches and run Auto-match, or choose printer tools manually."
                             : mProject.multiplePlates
                             ? QString("Plate %1 only. Use the plate menu beside the filename to switch plates. Review colors and bed placement.").arg(mProject.plate)
                             : mProject.vertexColors
                             ? "Vertex gradients approximated with four painted regions per face. Review the preview before saving."
                             : mProject.needsConversion()
                             ? mProject.formatName + " matched to this printer. Review the colors before saving a PrusaSlicer 3MF."
                             : sourceTools.isEmpty() || sourceTools.last().number <= mToolCount
                             ? "Choose a source color or click Original, then pick a spool. Click a color circle or pencil to edit colors."
                             : "Sources beyond the printer count start on the nearest spool. Review assignments "
                               "or run Auto-match colors.");
    mProgress->setValue(100);
    setBusy(false);
  }

  void processFile()
  {
    cancelAssignment();
    const Mapping tMap = mComparison->mapping();
    QSet<int> tTargets;
    for (int tTarget : tMap)
      tTargets.insert(tTarget);
    if (tTargets.contains(0))
    {
      const int tId = tMap.key(0);
      mExpand->setChecked(false);
      mComparison->selectTool(tId, false);
      QComboBox *tCombo = sourceTools.at(mSourceRows.value(tId)).targetCombo;
      tCombo->setFocus();
      QMessageBox::information(
          this, "Choose a printer tool",
          QString("Select a printer tool for source %1 before saving.").arg(tId));
      return;
    }
    // Use the same Qt widget picker as Open. Keep the merge notice inside
    // Save As, so a separate confirmation sheet cannot hide the file picker.
    const QFileInfo tSuggested(mProject.suggestedName());
    QFileDialog tDialog(this);
    tDialog.setOption(QFileDialog::DontUseNativeDialog, true);
    tDialog.setAcceptMode(QFileDialog::AcceptSave);
    tDialog.setFileMode(QFileDialog::AnyFile);
    tDialog.setWindowTitle(mProject.needsConversion() ? "Save converted PrusaSlicer 3MF" : "Save mapped 3MF as");
    filterProjectFiles(tDialog);
    tDialog.setDefaultSuffix("3mf");
    tDialog.setDirectory(dialogDirectory("dialogs/saveDirectory"));
    tDialog.selectFile(tSuggested.fileName());
    if (tTargets.size() < tMap.size())
    {
      tDialog.setLabelText(QFileDialog::FileName,
                           QString("%1 sources share %2 printer tools. File name")
                               .arg(tMap.size())
                               .arg(tTargets.size()));
      tDialog.setLabelText(QFileDialog::Accept, "Save and merge");
    }
    const QString tTarget = mComparison->profiles().outputTarget();
    if (mProject.needsConversion() || !tTarget.isEmpty())
    {
      const PrinterProfiles &tProfiles = mComparison->profiles();
      const QString tInfo = !tTarget.isEmpty()
          ? QString("Target printer • %1. Verify print and material settings in PrusaSlicer.").arg(tTarget)
          : QString("PrusaSlicer 3MF for %1 (%2 slots). Geometry and colors only. "
                                    "Replace the 0.4 mm placeholders with your actual printer profile before slicing.")
                                .arg(tProfiles.printers.at(tProfiles.active).name).arg(mToolCount);
      tDialog.setLabelText(QFileDialog::FileType, "Output");

      const QString tPlate = mProject.multiplePlates
          ? QString("Exporting plate %1 only. ").arg(mProject.plate) : QString();
      QLabel *tNote = new QLabel(tPlate + tInfo, &tDialog);
      tNote->setTextFormat(Qt::PlainText);
      tNote->setWordWrap(true);
      QGridLayout *tGrid = qobject_cast<QGridLayout *>(tDialog.layout());
      if (tGrid)
        tGrid->addWidget(tNote, tGrid->rowCount(), 0, 1, tGrid->columnCount());
      else
        tDialog.layout()->addWidget(tNote);
    }
    if (tDialog.exec() != QDialog::Accepted || tDialog.selectedFiles().isEmpty())
      return;
    QString tName = tDialog.selectedFiles().first();
    if (!tName.endsWith(".3mf", Qt::CaseInsensitive))
    {
      tName += ".3mf";
      if (QFile::exists(tName) &&
          QMessageBox::question(this, "Replace file?", tName + " already exists. Replace it?") !=
              QMessageBox::Yes)
        return;
    }
    mOutput = tName;
    startOperation(tName, true);
    mProject.outputTarget = tTarget;
    mWorker.begin(tName, mProject, tMap, rack(), mComparison->edits(), -1, mComparison->mixes());
  }
  QLineEdit *inputPathEdit = nullptr;
  QLabel *emptyPlaceholderLabel = nullptr;
  QComboBox *mMatchMode = nullptr;
  QPushButton *autoMatchBtn = nullptr;
  QPushButton *mResetMapping = nullptr;
  QPushButton *processBtn = nullptr;
  QLabel *statusLabel = nullptr;
  QScrollArea *mSourceScroll = nullptr;
  QHash<int, int> mSourceRows;
  QList<ToolSlot> sourceTools;
  QList<ToolSlot> printerTools;
  QSet<int> activeSourceTools;
};

/** Copy preferences once without overwriting newer settings or deleting old ones. */
static void migrateSettings()
{
  QSettings tCurrent("Salt City Software", MAPPER_APP_NAME);
  tCurrent.setFallbacksEnabled(false);
  if (tCurrent.contains("migration/settingsV1"))
    return;
  QSettings tPrevious("PrusaTools", "CoreOneIndx8ColorMapper");
  tPrevious.setFallbacksEnabled(false);
  for (const QString &tKey : tPrevious.allKeys())
    if (!tCurrent.contains(tKey))
      tCurrent.setValue(tKey,tPrevious.value(tKey));
  tCurrent.sync();
  if (tCurrent.status()==QSettings::NoError)
    tCurrent.setValue("migration/settingsV1",true);
}

int main(int argc, char *argv[])
{
  QApplication app(argc, argv);
  QApplication::setApplicationName(QStringLiteral(MAPPER_APP_NAME));
  QApplication::setApplicationDisplayName(QStringLiteral(MAPPER_APP_NAME));
  QApplication::setOrganizationName("Salt City Software");
  migrateSettings();
  QApplication::setApplicationVersion(QStringLiteral(MAPPER_VERSION));
  MainWindow window;
  window.show();
  if (app.arguments().size() > 1)
    window.openProject(app.arguments().at(1));
  return app.exec();
}

#include "main.moc"

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MainWindow.cpp
 * @brief Coordinate the printer, mapping and review steps.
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

#include "MainWindow.hpp"
#ifdef MAPPER_STORE
#include "StoreAccess.hpp"
#endif
#include <QListView>

namespace ColorMapper
{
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
QWidget *MainWindow::layerControls()
{
   QFrame *tBar = new QFrame;
   tBar->setObjectName("layerControls");
   tBar->setStyleSheet(R"(
      #layerControls {background:#191b20; border:1px solid #363b43; border-radius:7px;}
      #layerControls QPushButton {background:#292d33; border:1px solid #50565f; padding:0; border-radius:4px;}
      #layerControls QPushButton:hover {border-color:#ff7a24;}
      #layerControls QPushButton:disabled {color:#82868c;}
      #layerControls QLabel {font-size:13px; color:#c4cbd4;}
      #layerControls QComboBox, #layerControls QDoubleSpinBox {
         background:#272b31; color:#f4f6fa; border:1px solid #464c55; border-radius:4px; padding:4px;}
      #layerControls QComboBox:focus, #layerControls QDoubleSpinBox:focus {border-color:#ff7a24;}
      #layerControls QComboBox:disabled, #layerControls QDoubleSpinBox:disabled {color:#888f99;}
   )");
   // Keep these controls local to the mapped preview.
   QVBoxLayout *tRows = new QVBoxLayout(tBar);
   tRows->setContentsMargins(10, 5, 10, 5);
   tRows->setSpacing(4);
   QHBoxLayout *tRow = new QHBoxLayout;
   tRows->addLayout(tRow);
   tRow->setSpacing(4);
   tRow->addWidget(new QLabel("<b>Preview</b>"));
   mRenderMode = new QComboBox;
   mRenderMode->setObjectName("mappedRendering");
   mRenderMode->setAccessibleName("Mapped preview rendering");
   mRenderMode->addItems({"Blended", "Physical layers", "Realistic"});
   Studio::illustrateChoices(mRenderMode, true);
   mRenderMode->setToolTip("Blended shows the predicted color. Physical layers shows the estimated spool sequence. "
                           "Realistic blends unresolved layers. Zoom in to see individual layers.");
   tRow->addWidget(mRenderMode, 1);
   tRow->addWidget(new QLabel("Layer"));
   mLayerHeight = new QDoubleSpinBox;
   mLayerHeight->setObjectName("previewLayerHeight");
   mLayerHeight->setAccessibleName("Preview layer height in millimeters");
   mLayerHeight->setRange(.01, LayerPreview::DefaultHeight);
   mLayerHeight->setDecimals(3);
   mLayerHeight->setSingleStep(.01);
   mLayerHeight->setSuffix(" mm");
   mLayerHeight->setValue(LayerPreview::DefaultHeight);
   mLayerHeight->setKeyboardTracking(false);
   mLayerHeight->setToolTip("Preview only. 10 mm exaggerates the layers. Type the slicer height to see them at print scale.");
   mLayerHeight->setButtonSymbols(QAbstractSpinBox::NoButtons);
   mLayerHeight->setAlignment(Qt::AlignCenter);
   QPushButton *tLess = new QPushButton("−");
   QPushButton *tMore = new QPushButton("+");
   for (QPushButton *tButton : {tLess, tMore})
   {
      tButton->setFixedSize(27, 27);
      tButton->setAutoRepeat(true);
      tButton->setAccessibleName(tButton == tLess ? "Decrease preview layer height" : "Increase preview layer height");
      tButton->setToolTip(tButton->accessibleName());
   }
   // Route thickness adjustments through the same spin box as typed values.
   connect(tLess, &QPushButton::clicked, mLayerHeight, &QDoubleSpinBox::stepDown);
   connect(tMore, &QPushButton::clicked, mLayerHeight, &QDoubleSpinBox::stepUp);
   // Lock the step buttons together with the field for a known print height.
   QWidget *tHeightControls = new QWidget;
   QHBoxLayout *tSteps = new QHBoxLayout(tHeightControls);
   tSteps->setContentsMargins(0, 0, 0, 0);
   tSteps->addWidget(tLess);
   tSteps->addWidget(mLayerHeight);
   tSteps->addWidget(tMore);
   tRow->addWidget(tHeightControls);
   QHBoxLayout *tDirection = new QHBoxLayout;
   tRows->addLayout(tDirection);
   tDirection->addWidget(new QLabel("<b>Up</b>"));
   mBuildAxis = new QComboBox;
   mBuildAxis->setObjectName("previewBuildAxis");
   mBuildAxis->setAccessibleName("Preview build direction");
   mBuildAxis->addItem("Auto – Best appearance", Comparison::BestAppearance);
   mBuildAxis->addItem("Auto – Print simulation", 2);
   for (int tAxis = 0; tAxis < 3; ++tAxis)
   {
      mBuildAxis->addItem(QString("XYZ").mid(tAxis, 1), tAxis);
   }
   mBuildAxis->setCurrentIndex(1); // Start at print scale, even before the first project opens.
   // Use a widget list so the platform's light menu palette cannot obscure the axes.
   mBuildAxis->setView(new QListView(mBuildAxis));
   mBuildAxis->setMinimumHeight(34);
   mBuildAxis->setStyleSheet(R"(
      QComboBox {combobox-popup:0; background:#282e37; color:#ffffff; font-weight:bold;}
      QComboBox:disabled {color:#c8d1de;}
      QComboBox QAbstractItemView {background:#21262f; color:#ffffff;
         selection-background-color:#984103; selection-color:#ffffff;}
      QComboBox QAbstractItemView::item {min-height:30px; color:#ffffff;}
   )");
   mBuildAxis->setToolTip("Best appearance compares the three axes. Print simulation uses Z at print scale. "
                          "Manual X, Y and Z change the preview only. No option rotates the saved model.");
   tDirection->addWidget(mBuildAxis);
   mAxisNote = new QLabel;
   mAxisNote->setWordWrap(true);
   tDirection->addWidget(mAxisNote, 1);
   connect(mComparison, &Comparison::appearanceAxisChanged, this, &MainWindow::showAppearanceAxis,
           Qt::QueuedConnection);
   mRenderMode->setCurrentIndex(LayerPreview::Realistic);
   connect(mRenderMode, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
           this, &MainWindow::updateLayers);
   connect(mBuildAxis, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
           this, &MainWindow::updateLayers);
   connect(mLayerHeight, static_cast<void (QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged),
           this, &MainWindow::updateLayers);
   updateLayers();
   return tBar;
}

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
void MainWindow::updateLayers()
{
   const LayerPreview::Mode tMode = static_cast<LayerPreview::Mode>(mRenderMode->currentIndex());
   // Switching modes must never feed the exaggerated height into print simulation.
   const bool tPrint = mBuildAxis->currentIndex() == 1;
   if (mSimulating != tPrint)
   {
      const QSignalBlocker tBlock(mLayerHeight);
      mSimulating = tPrint;
      mLayerHeight->setMaximum(tPrint ? 2.0 : LayerPreview::DefaultHeight);
      mLayerHeight->setValue(tPrint ? mSimulationHeight : mDisplayHeight);
   }
   const bool tKnown = mProject.mOptics.mHeight > 0;
   const bool tLayers = tMode != LayerPreview::Blended;
   mBuildAxis->setEnabled(tLayers);
   mLayerHeight->parentWidget()->setEnabled(tLayers && !(tPrint && tKnown));
   mLayerHeight->setToolTip(tPrint ? "Project height when available. Otherwise enter your slicer height."
                                  : "Preview only. 10 mm exaggerates the layers.");
   if (tPrint)
   {
      mSimulationHeight = mLayerHeight->value();
      mAxisNote->setText(tKnown ? "Z · Project layer height" : "Z · Estimate. Enter your slicer height.");
   }
   else
   {
      mDisplayHeight = mLayerHeight->value();
      mAxisNote->setText(mBuildAxis->currentIndex() == 0 ? "Automatic · Preview only" : "Manual · Preview only");
   }
   if (!tLayers)
   {
      mAxisNote->setText("Blended colors have no layer direction.");
   }
   mComparison->setLayerPreview(tMode, mLayerHeight->value(), mBuildAxis->currentData().toInt());
}

//------------------------------------------------------------------------------
/**
 * @brief Show the winning axis after the preview finishes painting.
 * @details Ignore a queued result if the user has already switched modes.
 * @param aAxis Winning coordinate index.
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::showAppearanceAxis(int aAxis)
{
   if (mBuildAxis->currentIndex() == 0 && mRenderMode->currentIndex() != LayerPreview::Blended)
   {
      mAxisNote->setText(QString("Selected %1 · Preview only").arg(QString("XYZ").mid(aAxis, 1)));
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Initialize MainWindow for editing 3MF projects.
 *
 * @details Create and connect the shared controls before restoring layout and entering the first step.
 *
 * @param aParent Owning Qt widget.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
MainWindow::MainWindow(QWidget *aParent) : QWidget(aParent)
{
   setWindowTitle(QApplication::applicationDisplayName());
   resize(1440, 930);
   setMinimumWidth(790);
   populatePrusamentCustomColors();

   // Printer tools (loaded in your Prusa Core One INDX 8, T1..T8)
   mPrinterTools = {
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
   for (int tI = 9; tI <= Project::MaxTools; ++tI)
   {
      mPrinterTools.append(ToolSlot(tI, QString::number(tI - 3, 16).toUpper() + "C",
                                    tI <= QColorDialog::customCount()
                                        ? QColorDialog::customColor(tI - 1)
                                        : QColor::fromRgb(QColor::fromHsv((tI * 137) % 360, 175, 225).rgb())));
   }
   for (const ToolSlot &tTool : mPrinterTools)
   {
      mDefaultColors[tTool.mNumber] = tTool.mColor;
   }
   // Restore the selected printer before creating controls that depend on its slot count.
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   PrinterProfiles tProfiles;
   tProfiles.load(tSettings, mDefaultColors);
   const PrinterProfile &tActive = tProfiles.mPrinters.at(tProfiles.mActive);
   mToolCount = tActive.mCount;
   for (ToolSlot &tTool : mPrinterTools)
   {
      tTool.mColor = tActive.mColors.value(tTool.mNumber);
   }

   // Build the persistent window frame outside the step-specific panels.
   QVBoxLayout *tRoot = new QVBoxLayout(this);
   QMenuBar *tMenuBar = new QMenuBar(this);
   if (!tMenuBar->isNativeMenuBar())
   {
      tMenuBar->setStyleSheet("QMenuBar,QMenu {color:#fafafa;background:#191a1d;}"
                              "QMenuBar::item:selected,QMenu::item:selected {background:#b94d06;}");
   }
   QMenu *tHelp = tMenuBar->addMenu("&Help");
   QAction *tAbout = new QAction("About 3MFColorMixMapper", tHelp);
   tAbout->setMenuRole(QAction::AboutRole);
   tHelp->addAction(tAbout);
   connect(tAbout, &QAction::triggered, this, &MainWindow::showAbout);
#ifdef MAPPER_STORE
   StoreAccess::addHelp(this, tHelp);
   connect(tHelp->addAction("Open color sample"), &QAction::triggered, this, &MainWindow::openReviewSample);
#endif
   if (tMenuBar->isNativeMenuBar())
   {
      tRoot->setMenuBar(tMenuBar);
   }
   else
   {
      tMenuBar->hide();
   }
   mBody = new QWidget(this);
   tRoot->addWidget(mBody, 1);
   QVBoxLayout *tMainLayout = new QVBoxLayout(mBody);
   tMainLayout->setContentsMargins(0, 0, 0, 0);

   tRoot->setContentsMargins(0, 0, 0, 0);
   tRoot->setSpacing(0);
   tMainLayout->setSpacing(0);
   mBody->setObjectName("body");
   mBody->setStyleSheet(Studio::theme());

   // Keep file and history commands accessible when the workflow changes steps.
   QHBoxLayout *tHeader = new QHBoxLayout;
   tHeader->setContentsMargins(16, 7, 14, 7);
   tHeader->setSpacing(8);
   tMainLayout->addLayout(tHeader);
   QLabel *tLogo = new QLabel;
   tLogo->setPixmap(Studio::icon(Studio::Logo).pixmap(32, 32));
   tHeader->addWidget(tLogo);
   tHeader->addWidget(new QLabel("<span style='font-size:21px'><b>3MFColorMixMapper</b></span>"));
   tHeader->addSpacing(15);
   mOpen = Studio::action(tHeader, Studio::Folder, "Open a 3MF or OBJ file", "Open");
   QPushButton *tBrowseBtn = mOpen;

   tBrowseBtn->setShortcut(QKeySequence::Open);
   mInputPathEdit = new QLineEdit;
   mInputPathEdit->setReadOnly(true);
   mInputPathEdit->setAlignment(Qt::AlignLeft);
   mInputPathEdit->setPlaceholderText("Open or drop a .3mf or .obj file");
   mInputPathEdit->setAcceptDrops(false);
   setAcceptDrops(true);
   tHeader->addWidget(mInputPathEdit, 1);
   // Only projects with selectable plates need an active plate menu.
   mPlateButton = new QPushButton;
   mPlateButton->setObjectName("choosePlate");
   mPlateButton->setAccessibleName("Switch build plate");
   mPlateButton->setMenu(new QMenu(mPlateButton));
   mPlateButton->menu()->setStyleSheet("QMenu {color:white;background:#202125;}"
                                       "QMenu::item {padding:7px 22px;} QMenu::item:selected {background:#b94d06;}");
   connect(mPlateButton->menu(), &QMenu::triggered, this, &MainWindow::switchPlate);
   mPlateButton->hide();
   tHeader->addWidget(mPlateButton);
   QPushButton *tUndo = Studio::action(tHeader, Studio::Undo, "Undo");
   QPushButton *tRedo = Studio::action(tHeader, Studio::Redo, "Redo");
   tUndo->setEnabled(false);
   tRedo->setEnabled(false);
   tUndo->setShortcut(QKeySequence::Undo);
   tRedo->setShortcut(QKeySequence::Redo);
   QPushButton *tHelpButton = new QPushButton("?");
   tHelpButton->setObjectName("about");
   tHelpButton->setToolTip("About 3MFColorMixMapper");
   tHelpButton->setAccessibleName(tHelpButton->toolTip());
   tHelpButton->setFixedSize(28, 28);
   tHeader->addWidget(tHelpButton);
   connect(tHelpButton, &QPushButton::clicked, this, &MainWindow::showAbout);
   QPushButton *tColors = Studio::action(tHeader, Studio::Edit, "Colors and printer tools", "Colors && tools");
   connect(tColors, &QPushButton::clicked, this, &MainWindow::editSetup);
   buildSteps(tMainLayout);

   QFrame *tControls = new QFrame;
   mScope = tControls;
   tControls->setObjectName("controls");
   QHBoxLayout *tControlsLayout = new QHBoxLayout(tControls);
   // Group the navigation controls separately from the scrollable tool rows.
   tControlsLayout->setContentsMargins(0, 7, 0, 0);
   QPushButton *tWhole = new QPushButton("All matching parts");
   mPartOnly = new QPushButton("Clicked area only");
   Studio::pairButtons(tControls, tWhole, mPartOnly);
   tWhole->setToolTip("Change every part using the selected source tool. Individual overrides stay in place.");
   mPartOnly->setToolTip("Change just the connected patch highlighted in Original. Other parts keep their colors.");
   tWhole->setAccessibleName("All matching parts using the same source tool");
   mPartOnly->setAccessibleName("Only the clicked connected area");
   tWhole->setObjectName("allMatchingParts");
   mPartOnly->setObjectName("clickedAreaOnly");
   tControlsLayout->addWidget(tWhole);
   tControlsLayout->addWidget(mPartOnly);
   mPrinterGroup = new QLabel;
   mPrinterGroup->setObjectName("prompt");
   mPrinterGroup->setWordWrap(true);
   mPrinterGroup->setTextFormat(Qt::RichText);
   tControlsLayout->addSpacing(12);
   tControlsLayout->addWidget(mPrinterGroup, 1);

   QHBoxLayout *tHeading = new QHBoxLayout;
   QLabel *tTitle = new QLabel("Color mapping");
   tTitle->setObjectName("title");
   tHeading->addWidget(tTitle);
   tHeading->addStretch();
   QPushButton *tMore = new QPushButton("•••");
   // Keep less frequent palette operations in the overflow menu.
   tMore->setAccessibleName("Mapping options");
   tMore->setToolTip("File colors, restore and reset options");
   tMore->setObjectName("more");
   QMenu *tOptions = new QMenu(tMore);
   tMore->setMenu(tOptions);
   tHeading->addWidget(tMore);
   mOpticalMode = tOptions->addAction("Use filament optics (experimental)");
   mOpticalMode->setCheckable(true);
   mOpticalMode->setChecked(true);
   connect(mOpticalMode, &QAction::toggled, this, &MainWindow::changeOptics);
   tOptions->addSeparator();
   mFileColors = tOptions->addAction("File colors…");
   mAuthorColors = tOptions->addAction("Use author colors");
   tOptions->addSeparator();
   mClear = tOptions->addAction("Clear selection");
   mResetParts = tOptions->addAction("Reset parts");
   mResetMapping = tOptions->addAction("Reset mapping");
   mClear->setEnabled(false);
   mResetParts->setEnabled(false);
   connect(mFileColors, &QAction::triggered, this, &MainWindow::showFileColors);
   connect(mAuthorColors, &QAction::triggered, this, &MainWindow::restoreAuthorColors);
   QHBoxLayout *tMatchRow = new QHBoxLayout;
   // Present matching policy separately from preview appearance.
   mMatchMode = new QComboBox;
   mMatchMode->setAccessibleName("Auto-match mode");
   mMatchMode->addItem("Physical colors only", int(ColorMix::Mode::Physical));
   mMatchMode->addItem("Virtual only when needed", int(ColorMix::Mode::Needed));
   mMatchMode->addItem("All virtual colors", int(ColorMix::Mode::All));
   mMatchMode->addItem("Reduce banding", int(ColorMix::Mode::Smooth));
   Studio::illustrateChoices(mMatchMode, false);
   mMatchMode->setCurrentIndex(1);
   mMatchMode->setEnabled(false);
   mMatchMode->setToolTip("Physical uses the closest loaded spool and removes virtual tools.\n"
                          "When needed adds a blend if it improves a missing color.\n"
                          "All uses blends even for exact matches.\nReduce banding favors solid spools or low-contrast pairs.\nChanging modes resets this plate and matches "
                          "immediately. Undo restores your edits.");

   mAutoMatchBtn = Studio::action(tMatchRow, Studio::Match, "Auto-match colors", "Auto-match");
   mAutoMatchBtn->setObjectName("match");
   mAutoMatchBtn->setEnabled(false);
   tMatchRow->addWidget(mMatchMode, 1);
   mResetMapping->setEnabled(false);
   mResetMapping->setToolTip("Restore this plate's opening colors and assignments. Clear part overrides "
                             "and custom blends. Keep the current printer, spools and mode. Undo is available.");

   mSplitter = new QSplitter(Qt::Horizontal, mBody);
   mSplitter->setChildrenCollapsible(false);
   // The splitter controls how much room the two previews share with the inspector.
   mSplitter->setHandleWidth(4);
   QWidget *tCanvas = new QWidget;
   QVBoxLayout *tPreviewLayout = new QVBoxLayout(tCanvas);
   tPreviewLayout->setContentsMargins(12, 12, 12, 10);
   mComparison = new Comparison(tCanvas);
   tPreviewLayout->addWidget(mComparison, 1);
   tPreviewLayout->addWidget(layerControls());
   tPreviewLayout->addWidget(tControls);
   mSplitter->addWidget(tCanvas);
   mComparison->initializeProfiles(tProfiles);
   // Camera gestures and toolbar actions operate on the same view state.
   mNav = new QFrame(mComparison);
   mNav->setObjectName("nav");
   QHBoxLayout *tNav = new QHBoxLayout(mNav);
   tNav->setContentsMargins(8, 5, 8, 5);
   QPushButton *tOrbit = Studio::action(tNav, Studio::Orbit, "Rotate");
   QPushButton *tPan = Studio::action(tNav, Studio::Pan, "Pan");
   Studio::pairButtons(mNav, tOrbit, tPan);
   connect(tPan, &QPushButton::toggled, mComparison, &Comparison::setPanMode);
   QPushButton *tZoom = Studio::action(tNav, Studio::Zoom, "Zoom in (scroll to zoom out)");
   connect(tZoom, &QPushButton::clicked, mComparison, &Comparison::zoomIn);
   mExpand = Studio::action(tNav, Studio::Expand, "Enlarge preview");
   mExpand->setCheckable(true);
   QPushButton *tReset = Studio::action(tNav, Studio::Reset, "Reset view");
   mLink = new QLabel(mComparison);
   mLink->setAttribute(Qt::WA_TransparentForMouseEvents);
   QPixmap tChain(80, 80);
   tChain.fill(Qt::transparent);
   QPainter tPainter(&tChain);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.translate(40, 40);
   tPainter.setPen(QPen(QColor("#777"), 2));
   tPainter.setBrush(QColor("#1a1b1d"));
   tPainter.drawEllipse(-38, -38, 76, 76);
   tPainter.rotate(-45);
   tPainter.setPen(QPen(Qt::white, 3));
   tPainter.drawRoundedRect(-20, -7, 17, 14, 6, 6);
   tPainter.drawRoundedRect(3, -7, 17, 14, 6, 6);
   tPainter.drawLine(-10, 0, 10, 0);
   tPainter.end();
   tChain.setDevicePixelRatio(2);
   mLink->setPixmap(tChain);
   mLink->resize(40, 40);
   mComparison->installEventFilter(this);
   // Let Qt finish the paint event before changing the progress bar or layout.
   connect(mComparison, &Comparison::previewsPainted, this, &MainWindow::finishPreview, Qt::QueuedConnection);
   mComparison->setToolTip("Drag to rotate, scroll to zoom, Shift-drag to pan.");
   QUndoStack &tHistory = mComparison->history();
   connect(&tHistory, &QUndoStack::canUndoChanged, tUndo, &QPushButton::setEnabled);
   connect(&tHistory, &QUndoStack::canRedoChanged, tRedo, &QPushButton::setEnabled);
   connect(mComparison, &Comparison::configurationChanged, this, &MainWindow::syncSetup);
   connect(mComparison, &Comparison::swatchChanged, this, &MainWindow::syncSwatch);
   connect(mComparison, &Comparison::mappingChanged, this, &MainWindow::syncDropdowns);
   connect(mComparison, &Comparison::partEditsChanged, mResetParts, &QAction::setEnabled);
   // Send edits through the shared history so either pane can initiate undo.
   connect(tUndo, &QPushButton::clicked, this, &MainWindow::undoEdit);
   connect(tRedo, &QPushButton::clicked, this, &MainWindow::redoEdit);
   connect(mComparison, &Comparison::toolSelected, this, &MainWindow::selectionPicked);
   // A selection made in the previous scope must never apply to a wider area.
   connect(mPartOnly, &QPushButton::toggled, this, &MainWindow::cancelAssignment);
   connect(mPartOnly, &QPushButton::toggled, mComparison, &Comparison::setPartMode);
   connect(mPartOnly, &QPushButton::toggled, this, &MainWindow::updatePrompt);
   connect(mResetParts, &QAction::triggered, this, &MainWindow::resetParts);
   connect(mComparison, &Comparison::sharedMesh, this, &MainWindow::linkedPart);
   connect(mComparison, &Comparison::originalPicked, this, &MainWindow::beginAssignment);
   connect(mClear, &QAction::triggered, this, &MainWindow::clearSelection);
   QShortcut *tEscape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
   connect(tEscape, &QShortcut::activated, this, &MainWindow::clearSelection);
   mTools = new QScrollArea(mSplitter);
   mTools->setWidgetResizable(true);
   mTools->setFrameShape(QFrame::NoFrame);
   mTools->setMinimumWidth(395);
   mSplitter->setStretchFactor(0, 1);
   mSplitter->setStretchFactor(1, 0);
   QWidget *tPanel = new QWidget();
   mTools->setWidget(tPanel);

   mSplitter->addWidget(mTools);
   mSplitter->setSizes(QList<int>() << 925 << 510);
   tMainLayout->addWidget(mSplitter, 1);
   connect(tReset, &QPushButton::clicked, mComparison, &Comparison::resetView);
   connect(mExpand, &QPushButton::toggled, this, &MainWindow::expandPreview);

   tPanel->setObjectName("panel");
   QPalette tDark = tPanel->palette();
   tDark.setColor(QPalette::Window, QColor("#131416"));
   tDark.setColor(QPalette::Base, QColor("#131416"));
   // Keep the scroll viewport consistent with the dark inspector behind it.
   mTools->setPalette(tDark);
   tPanel->setPalette(tDark);
   tPanel->setAutoFillBackground(true);
   tPanel->setAttribute(Qt::WA_StyledBackground);
   QVBoxLayout *tPanelLayout = new QVBoxLayout(tPanel);
   tPanelLayout->setContentsMargins(15, 12, 15, 12);
   tPanelLayout->setSpacing(10);
   mTarget = new PrinterButton(tPanel);
   connect(mTarget, &QPushButton::clicked, this, &MainWindow::chooseTarget);
   tPanelLayout->addWidget(mTarget);
   refreshPrinterTarget();

   mProfilesPanel = new QWidget;
   tPanelLayout->addWidget(mProfilesPanel);
   QVBoxLayout *tSetup = new QVBoxLayout(mProfilesPanel);
   tSetup->setContentsMargins(0, 6, 0, 4);
   tSetup->setSpacing(14);
   QLabel *tSetupTitle = new QLabel("Printer profile");
   tSetupTitle->setObjectName("title");
   tSetup->addWidget(tSetupTitle);

   // Construct the source mapping panel once, then replace its rows on load.
   mMappingPanel = new QFrame;
   mMappingPanel->setObjectName("mapping");
   tPanelLayout->addWidget(mMappingPanel, 6);
   QVBoxLayout *tLeft = new QVBoxLayout(mMappingPanel);
   tLeft->setContentsMargins(0, 6, 0, 0);
   tLeft->setSpacing(6);
   tLeft->addLayout(tHeading);
   tLeft->addLayout(tMatchRow);
   QFrame *tColumns = new QFrame;
   tColumns->setObjectName("columns");
   QHBoxLayout *tLabels = new QHBoxLayout(tColumns);
   tLabels->setContentsMargins(12, 4, 12, 4);
   tLabels->addWidget(new QLabel("Source"), 1);
   tLabels->addSpacing(38);
   tLabels->addWidget(new QLabel("Printer tool"), 1);
   tLeft->addWidget(tColumns);
   mEmptyPlaceholderLabel = new QLabel("Open a 3MF or OBJ file to see its source tools.");
   mEmptyPlaceholderLabel->setAlignment(Qt::AlignCenter);
   tLeft->addWidget(mEmptyPlaceholderLabel, 1);
   mSourceScroll = new QScrollArea;
   mSourceScroll->setWidgetResizable(true);
   mSourceScroll->setFrameShape(QFrame::NoFrame);
   mSourceScroll->setMinimumHeight(64);
   tLeft->addWidget(mSourceScroll, 1);

   mRackPanel = new QFrame;
   mRackPanel->setObjectName("rack");
   tPanelLayout->addWidget(mRackPanel, 5);
   QVBoxLayout *tRackLayout = new QVBoxLayout(mRackPanel);
   tRackLayout->setContentsMargins(0, 6, 0, 0);
   tRackLayout->setSpacing(6);
   // The profile index identifies the active rack, independent of its display name.
   mProfile = new QComboBox;
   mProfile->setObjectName("profile");
   mProfile->setAccessibleName("Saved printer profiles");
   mProfile->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
   mProfile->setMinimumHeight(38);
   mProfile->setFocusPolicy(Qt::StrongFocus);
   mProfile->installEventFilter(this);
   connect(mProfile, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this, &MainWindow::switchProfile);
   QHBoxLayout *tProfileHeader = new QHBoxLayout;
   QLabel *tProfileLabel = new QLabel("Profile");
   tProfileLabel->setBuddy(mProfile);
   tProfileHeader->addWidget(tProfileLabel);
   tProfileHeader->addWidget(mProfile, 1);
   QPushButton *tManage = new QPushButton("Manage");
   tManage->setObjectName("manageProfiles");
   tManage->setMinimumHeight(38);
   tManage->setAccessibleName("Manage printer profiles");
   tManage->setToolTip("Manage, import or export printer profiles");
   // Collect profile operations behind one menu to leave room for long names.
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
   connect(tMenu, &QMenu::triggered, this, &MainWindow::manageProfile);
   tManage->setMenu(tMenu);
   tProfileHeader->addWidget(tManage);
   // Store the policy with the profile. The selected target resolves Automatic at export.
   mWipeTower = new QComboBox;
   mWipeTower->setObjectName("wipeTower");
   mWipeTower->setAccessibleName("Wipe Tower");
   mWipeTower->addItem("Automatic", int(WipeTowerMode::Automatic));
   mWipeTower->addItem("Enabled", int(WipeTowerMode::Enabled));
   mWipeTower->addItem("Disabled", int(WipeTowerMode::Disabled));
   mWipeTower->setMinimumHeight(36);
   mWipeTower->setFocusPolicy(Qt::StrongFocus);
   mWipeTower->installEventFilter(this);
   mWipeTower->setToolTip("Automatic turns the tower off for INDX and single-tool targets, on for XL and "
                          "shared-nozzle multi-material targets, and otherwise keeps the project setting.");
   connect(mWipeTower, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
           this, &MainWindow::setWipeTower);
   syncProfileList();
   mMixButton = new QPushButton("+ ColorMix");
   mMixButton->setMinimumHeight(38);
   mMixButton->setObjectName("match");
   mMixButton->setToolTip("Create virtual extruders from two or three physical spools");
   connect(mMixButton, &QPushButton::clicked, this, &MainWindow::editMixes);
   tSetup->addLayout(tProfileHeader);
   QHBoxLayout *tTowerRow = new QHBoxLayout;
   QLabel *tTowerLabel = new QLabel("Wipe Tower");
   tTowerLabel->setBuddy(mWipeTower);
   tTowerRow->addWidget(tTowerLabel);
   tTowerRow->addWidget(mWipeTower, 1);
   tSetup->addLayout(tTowerRow);
   QLabel *tInstructions = new QLabel("Choose the printer and nozzle above, then check that the spools below match "
                                      "what is loaded. Use the pencil to edit a color.");
   tInstructions->setWordWrap(true);
   tSetup->addWidget(tInstructions);
   QPushButton *tSetupButton = new QPushButton("Edit slot count and colors…");
   tSetupButton->setObjectName("match");
   connect(tSetupButton, &QPushButton::clicked, this, &MainWindow::editSetup);
   tSetup->addWidget(tSetupButton);
   QHBoxLayout *tRackHeading = new QHBoxLayout;
   // The rack heading and physical spools are shared by the first two steps.
   QLabel *tLoaded = new QLabel("Loaded filament");
   tLoaded->setObjectName("title");
   tRackHeading->addWidget(tLoaded);
   tRackHeading->addStretch();
   QPushButton *tDetails = new QPushButton("Filaments…");
   tDetails->setToolTip("Edit spool profiles and search or update filament databases");
   tDetails->setObjectName("match");
   connect(tDetails, &QPushButton::clicked, this, &MainWindow::editFilaments);
   tRackHeading->addWidget(tDetails);
   mMixButton->setObjectName("mix");
   tRackHeading->addWidget(mMixButton);
   QPushButton *tEditRack = Studio::action(tRackHeading, Studio::Edit, "Edit loaded filament colors");
   connect(tEditRack, &QPushButton::clicked, this, &MainWindow::editSetup);
   tRackLayout->addLayout(tRackHeading);
   mMixStrip = new QScrollArea;
   mMixStrip->setFrameShape(QFrame::NoFrame);
   mMixStrip->setFixedHeight(55);
   mMixStrip->setWidgetResizable(true);
   mMixStrip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
   tRackLayout->addWidget(mMixStrip);
   mRackScroll = new QScrollArea;
   mRackScroll->setFrameShape(QFrame::NoFrame);
   mRackScroll->setWidgetResizable(true);
   mRackScroll->setMinimumHeight(110);
   QWidget *tSpools = new QWidget;
   tSpools->setObjectName("spools");
   mRackScroll->setWidget(tSpools);
   tSpools->setAutoFillBackground(false);
   tRackLayout->addWidget(mRackScroll, 1);
   // Keep spool controls available for profile changes without recreating them on each switch.
   QGridLayout *tSpoolLayout = new QGridLayout(tSpools);
   tSpoolLayout->setContentsMargins(0, 0, 0, 0);
   tSpoolLayout->setSpacing(8);
   tSpoolLayout->setSizeConstraint(QLayout::SetMinimumSize);
   for (int tI = 0; tI < mPrinterTools.size(); ++tI)
   {
      ToolSlot &tSlot = mPrinterTools[tI];
      tSlot.mSlotLabel = toolButton(tI + 1, true);
      tSlot.mSlotLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
      tSlot.mSlotLabel->setMinimumSize(78, 98);
      tSlot.mSlotLabel->setMaximumHeight(132);
      tSlot.mColorBtn = editButton();
      tSlot.mColorBtn->setProperty("row", tI);
      connect(tSlot.mColorBtn, &QPushButton::clicked, this, &MainWindow::editPrinter);
      updateButtonAppearance(tSlot, true);
      QWidget *tCell = new QWidget;
      QGridLayout *tColumn = new QGridLayout(tCell);
      tColumn->setContentsMargins(0, 0, 0, 0);
      tColumn->addWidget(tSlot.mSlotLabel, 0, 0);
      tColumn->addWidget(tSlot.mColorBtn, 0, 0, Qt::AlignLeft | Qt::AlignTop);
      tSpoolLayout->addWidget(tCell, tI / 4, tI % 4);
      tCell->setVisible(tI < mToolCount);
   }

   tSpoolLayout->setAlignment(Qt::AlignTop);
   buildReview(tPanelLayout);
   // Source tools are populated when a project opens.
   setVisibleSourceTools({});
   refreshTargetDropdowns(true);
   updatePreview(); // Printer swatches can be edited before opening the first project.

   QHBoxLayout *tBottomLayout = new QHBoxLayout();
   mProgress = new QProgressBar(this);
   mProgress->setRange(0, 100);
   mProgress->setMinimumHeight(24);
   mProgress->hide();
   mDismiss.setSingleShot(true);
   connect(&mDismiss, &QTimer::timeout, mProgress, &QWidget::hide);
   mStop = new QPushButton("Cancel loading", this);
   // Cancellation remains available only while a file operation is active.
   mStop->hide();
   tBottomLayout->addWidget(mProgress, 1);
   tBottomLayout->addWidget(mStop);
   tRoot->addLayout(tBottomLayout);
   connect(mStop, &QPushButton::clicked, this, &MainWindow::cancelOperation);
   connect(&mWorker, &ProjectWorker::objSizeRequested, this, &MainWindow::chooseObjSize, Qt::QueuedConnection);
   connect(&mWorker, &ProjectWorker::progress, this, &MainWindow::showProgress, Qt::QueuedConnection);
   connect(&mWorker, &QThread::finished, this, &MainWindow::finishOperation, Qt::QueuedConnection);

   mStatusLabel = new QLabel("Open or drop a 3MF or OBJ file here. Your printer profile is saved automatically.", this);
   mStatusLabel->setStyleSheet("background:#0e0f11;color:#bfc0c2;padding:3px 16px;font-size:12px;");
   mStatusLabel->setTextFormat(Qt::PlainText);
   mStatusLabel->setWordWrap(true);
   tRoot->addWidget(mStatusLabel);

   connect(tBrowseBtn, &QPushButton::clicked, this, &MainWindow::browseInputFile);
   connect(mResetMapping, &QAction::triggered, this, &MainWindow::resetMapping);
   connect(mMatchMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::matchModeChanged);
   connect(mAutoMatchBtn, &QPushButton::clicked, this, &MainWindow::autoMatchClosestColors);
   connect(mProcessBtn, &QPushButton::clicked, this, &MainWindow::processFile);

   // Start at printer setup and restore the saved layout before the first user action.
   setStage(Stage::Printer);
   restoreWindowLayout();
   connect(qApp, &QCoreApplication::aboutToQuit, this, &MainWindow::saveWindowLayout);
}

//------------------------------------------------------------------------------
/**
 * @brief Restore the window before its first show.
 *
 * @details Qt adjusts the geometry for the available screens and scales the pane sizes to fit. Qt can
 *    adapt a saved frame to the screens currently connected.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::restoreWindowLayout()
{
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   const QByteArray tGeometry = tSettings.value("window/geometry").toByteArray();
   if (!tGeometry.isEmpty())
   {
      restoreGeometry(tGeometry);
   }

   const int tPreview = tSettings.value("window/previewWidth").toInt();
   const int tTools = tSettings.value("window/toolsWidth").toInt();
   if (tPreview > 0 && tTools > 0)
   {
      mSplitter->setSizes(QList<int>() << tPreview << tTools);
   }
}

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
void MainWindow::saveWindowLayout()
{
   QSettings tSettings(QSettings::defaultFormat(), QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
   tSettings.setValue("window/geometry", saveGeometry());
   const QList<int> tSizes = mTools->isHidden() ? mNormalSizes : mSplitter->sizes();
   if (tSizes.size() == 2 && tSizes.at(0) > 0 && tSizes.at(1) > 0)
   {
      tSettings.setValue("window/previewWidth", tSizes.at(0));
      tSettings.setValue("window/toolsWidth", tSizes.at(1));
   }
}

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
void MainWindow::populatePrusamentCustomColors()
{
   const QList<QColor> tPrusamentPalette = {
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

   for (int tI = 0; tI < tPrusamentPalette.size() && tI < QColorDialog::customCount(); ++tI)
   {
      QColorDialog::setCustomColor(tI, tPrusamentPalette[tI]);
   }
}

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
QPushButton *MainWindow::editButton()
{
   QPushButton *tButton = new QPushButton(Studio::icon(Studio::Edit), QString());
   tButton->setObjectName("pencil");
   tButton->setFixedSize(30, 30);
   tButton->setIconSize(QSize(15, 15));
   return tButton;
}

//------------------------------------------------------------------------------
/**
 * @brief Choose a 3MF or OBJ model with the desktop file picker.
 *
 * @details Only an accepted input selection starts a file operation.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::browseInputFile()
{
   // Keep the dialog local so a canceled selection leaves the document unchanged.
   QFileDialog tDialog(this);
   tDialog.setWindowTitle("Open 3MF or OBJ model");
   tDialog.setAcceptMode(QFileDialog::AcceptOpen);
   tDialog.setFileMode(QFileDialog::ExistingFile);
   tDialog.setNameFilter("Models (*.3mf *.3MF *.3Mf *.3mF *.obj *.OBJ *.Obj *.oBj *.obJ *.OBj *.ObJ *.oBJ)");
   tDialog.setDirectory(dialogDirectory("dialogs/openDirectory"));
   if (tDialog.exec() == QDialog::Accepted && !tDialog.selectedFiles().isEmpty())
   {
      const QString tPath = tDialog.selectedFiles().first();
      if (tPath.endsWith(".3mf", Qt::CaseInsensitive) || tPath.endsWith(".obj", Qt::CaseInsensitive))
      {
         openProject(tPath, true);
      }
      else
      {
         QMessageBox::information(this, "Open model", "Choose a .3mf or .obj file.");
      }
   }
}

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
void MainWindow::processFile()
{
   cancelAssignment();
   const Mapping tMap = mComparison->mapping();
   QSet<int> tTargets;
   for (int tTarget : tMap)
   {
      tTargets.insert(tTarget);
   }
   if (tTargets.contains(0))
   {
      const int tId = tMap.key(0);
      mExpand->setChecked(false);
      mComparison->selectTool(tId, false);
      QComboBox *tCombo = mSourceTools.at(mSourceRows.value(tId)).mTargetCombo;
      tCombo->setFocus();
      QMessageBox::information(this, "Choose a printer tool",
                               QString("Select a printer tool for source %1 before saving.").arg(tId));
      return;
   }
   // Review already lists merged colors and printer settings. Keep the system picker native.
   const QFileInfo tSuggested(mProject.suggestedName());
   // Keep the dialog local so a canceled selection leaves the document unchanged.
   QFileDialog tDialog(this);
   tDialog.setAcceptMode(QFileDialog::AcceptSave);
   tDialog.setFileMode(QFileDialog::AnyFile);
   tDialog.setWindowTitle(mProject.needsConversion() ? "Save converted PrusaSlicer 3MF" : "Save mapped 3MF as");
   tDialog.setNameFilter("3MF projects (*.3mf *.3MF *.3Mf *.3mF)");
   tDialog.setDefaultSuffix("3mf");
   tDialog.setDirectory(dialogDirectory("dialogs/saveDirectory"));
   // Suggest a separate file so the source project remains available.
   tDialog.selectFile(tSuggested.fileName());
   const QString tTarget = mComparison->profiles().outputTarget();
   if (tDialog.exec() != QDialog::Accepted || tDialog.selectedFiles().isEmpty())
   {
      return;
   }
   QString tName = tDialog.selectedFiles().first();
   if (!tName.endsWith(".3mf", Qt::CaseInsensitive))
   {
      tName += ".3mf";
      if (QFile::exists(tName) &&
          QMessageBox::question(this, "Replace file?", tName + " already exists. Replace it?") != QMessageBox::Yes)
      {
         return;
      }
   }
#ifdef MAPPER_STORE
   // The selected URL must match the name the save panel authorized.
   if (tName != tDialog.selectedFiles().first())
   {
      QMessageBox::warning(this, "Save project", "Please choose a filename ending in .3mf.");
      return;
   }
   if (!StoreAccess::prepareOutput(this, tName))
   {
      return;
   }
#endif
   // Capture profile and optical settings before handing the snapshot to the worker.
   mOutput = tName;
   startOperation(tName, true);
   mProject.mOutputTarget = tTarget;
   const PrinterProfiles &tActiveProfiles = mComparison->profiles();
   mProject.mOutputTower = tActiveProfiles.mPrinters.at(tActiveProfiles.mActive).mTowerMode;
   mProject.mOutputWeights = mComparison->optics();
   mWorker.begin(tName, mProject, tMap, rack(), mComparison->edits(), -1, mComparison->mixes());
}
} // namespace ColorMapper

// UNCLASSIFIED

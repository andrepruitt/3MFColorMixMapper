// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file WindowTests.cpp */

#include "MainWindow.hpp"
#include "ObjSizeDialog.hpp"
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QInputDialog>
#include <QListWidget>
#include <iostream>

namespace ColorMapper
{
namespace
{
/**
 * Stop the interaction sequence when a control violates its contract.
 * @param aCondition Expected condition.
 * @param aMessage Failure diagnostic.
 */
void require(bool aCondition, const char *aMessage)
{
   if (!aCondition)
   {
      throw std::runtime_error(aMessage);
   }
}

/**
 * Process queued events while a worker or timer is active.
 * @param aMilliseconds Minimum wait in milliseconds.
 */
void pump(int aMilliseconds)
{
   QElapsedTimer tClock;
   tClock.start();
   do
   {
      QApplication::processEvents(QEventLoop::AllEvents, 10);
      QThread::msleep(3);
   } while (tClock.elapsed() < aMilliseconds);
}

/**
 * Simulate a user click.
 * @param aParent Widget containing the requested control.
 * @param aText Button caption.
 */
void click(QWidget &aParent, const QString &aText)
{
   for (QPushButton *tButton : aParent.findChildren<QPushButton *>())
   {
      if (tButton->text() == aText)
      {
         require(tButton->isEnabled(), "Button disabled");
         tButton->click();
         return;
      }
   }
   throw std::runtime_error(("Missing button " + aText).toStdString());
}

/**
 * Cancel the active modal dialog.
 */
void rejectDialog()
{
   QDialog *tDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
   if (tDialog)
   {
      tDialog->reject();
   }
}

/**
 * Accept the current dialog as a user would.
 */
void acceptDialog()
{
   QDialog *tDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
   if (tDialog)
   {
      tDialog->accept();
   }
}

/**
 * Enter a distinct name for the temporary printer.
 */
void nameProfile()
{
   QInputDialog *tName = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
   if (tName)
   {
      tName->setTextValue("Studio");
      tName->accept();
   }
}

/**
 * Confirm removal from the isolated test profile collection.
 */
void confirmDeletion()
{
   QMessageBox *tBox = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
   if (tBox && tBox->button(QMessageBox::Yes))
   {
      tBox->button(QMessageBox::Yes)->click();
   }
}

/**
 * Select the second occupied plate after both thumbnails finish.
 */
void choosePair()
{
   QDialog *tPicker = qobject_cast<QDialog *>(QApplication::activeModalWidget());
   QListWidget *tList = tPicker ? tPicker->findChild<QListWidget *>("plateGallery") : nullptr;
   if (tList && tList->count() == 2 && tList->item(0)->data(Qt::UserRole + 4).toBool() &&
       tList->item(1)->data(Qt::UserRole + 4).toBool() && !tList->grab().isNull())
   {
      tList->setCurrentRow(1);
      tPicker->accept();
   }
}

/** Test color validation, author reset and a canceled pick without writing preferences. */
void checkColorRow()
{
   ColorRow tRow("Ink", Qt::red, Qt::blue, true);
   tRow.findChild<QLineEdit *>("Ink")->setText("xyz");
   require(!tRow.valid(), "Invalid hex accepted");
   click(tRow, "Use original");
   require(tRow.valid() && tRow.color() == Qt::blue, "Original swatch");
   QTimer::singleShot(40, rejectDialog);
   click(tRow, "");
   require(tRow.color() == Qt::blue, "Canceled picker changed color");
   tRow.load(Qt::green);
   require(tRow.color() == Qt::green, "Loaded RGB value");
}

/**
 * Verify profile editing and palette preservation.
 * @param aProfiles Initial printer collection.
 */
void checkSetup(const PrinterProfiles &aProfiles)
{
   ColorSetup tSetup(nullptr, {{1, Qt::red}}, {{1, Qt::blue}}, aProfiles, {}, {});
   QComboBox *tNames = tSetup.findChild<QComboBox *>("profiles");
   QLineEdit *tSearch = tSetup.findChild<QLineEdit *>("presetSearch");
   QListWidget *tList = tSetup.findChild<QListWidget *>("presets");
   require(tSearch && tList && tNames && tList->count() > 1, "Preset controls");
   tSearch->setText("Prusa");
   tSearch->clear();
   tList->setCurrentRow(1);
   click(tSetup, "+");
   const int tCount = tNames->count();
   QTimer::singleShot(40, nameProfile);
   click(tSetup, "Save as…");
   require(tNames->count() == tCount + 1 && tNames->currentText() == "Studio", "Copy profile");
   QTimer::singleShot(40, rejectDialog);
   click(tSetup, "Rename");
   require(tNames->currentText() == "Studio", "Canceled rename");
   tNames->setCurrentIndex(0);
   tNames->setCurrentIndex(tCount);
   QTimer::singleShot(40, confirmDeletion);
   click(tSetup, "Delete");
   click(tSetup, "Apply");
   require(tSetup.result() == QDialog::Accepted && tSetup.profiles().mPrinters.size() == tCount &&
               tSetup.sources().value(1) == Qt::red,
           "Applying profile lost source color or profile");
}

/**
 * Verify adding and removing one blend preserves existing recipes.
 * @param aRack Loaded filament colors.
 */
void checkMixes(const Palette &aRack)
{
   MixDialog tDialog(nullptr, aRack, {});
   const QJsonArray tFirst = tDialog.recipes();
   require(tFirst.size() == 1, "Initial recipe");
   click(tDialog, "+ Add");
   require(tDialog.recipes().size() == 2, "Append recipe");
   click(tDialog, "Remove last");
   require(tDialog.recipes() == tFirst, "Remove recipe");
}
} // namespace

class WindowTests
{
   //------------------------------------------------------------------------------
   /** @brief Exercise all axes, unit overrides, reset and a planar model. */
   //------------------------------------------------------------------------------
   static void checkSizingControls()
   {
      ObjSizeDialog tDialog(ObjSize{QVector3D(0.1f, 0.15f, 0.05f), QString()}, "bottle.obj", nullptr);
      QComboBox *tUnits = tDialog.findChild<QComboBox *>();
      QDoubleSpinBox *tX = tDialog.findChild<QDoubleSpinBox *>("sizeX");
      QDoubleSpinBox *tY = tDialog.findChild<QDoubleSpinBox *>("sizeY");
      QDoubleSpinBox *tZ = tDialog.findChild<QDoubleSpinBox *>("sizeZ");
      require(tUnits->currentData() == "m" && tY->value() == 150, "Meter estimate");
      tX->setValue(40);
      require(tY->value() == 60 && tZ->value() == 20, "X scaling");
      tY->setValue(30);
      require(tX->value() == 20 && tZ->value() == 10, "Y scaling");
      tZ->setValue(15);
      require(tX->value() == 30 && tY->value() == 45, "Z scaling");
      tUnits->setCurrentIndex(tUnits->findData("in"));
      require(tX->value() == 2.54, "Unit override");
      tDialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Reset)->click();
      require(tDialog.scale() == 1000 && tY->value() == 150, "Reset scale");
      ObjSizeDialog tFlat(ObjSize{QVector3D(10, 0, 50), "cm"}, "sheet.obj", nullptr);
      require(!tFlat.findChild<QDoubleSpinBox *>("sizeY")->isEnabled() && tFlat.scale() == 10, "Flat axis");
   }

   //------------------------------------------------------------------------------
   /** @brief Reject the active OBJ size dialog to verify cancellation. */
   //------------------------------------------------------------------------------
   static void cancelSizing()
   {
      ObjSizeDialog *tDialog = dynamic_cast<ObjSizeDialog *>(QApplication::activeModalWidget());
      if (tDialog)
      {
         tDialog->reject();
      }
   }

   //------------------------------------------------------------------------------
   /** @brief Resize the full assembly to 120 mm along X and import. */
   //------------------------------------------------------------------------------
   static void applySizing()
   {
      ObjSizeDialog *tDialog = dynamic_cast<ObjSizeDialog *>(QApplication::activeModalWidget());
      if (tDialog)
      {
         tDialog->findChild<QDoubleSpinBox *>("sizeX")->setValue(120);
         tDialog->findChild<QPushButton *>("import")->click();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Check the asynchronous import dialog and saved coordinates.
    *
    * @param aWindow Window with a previously loaded project.
    */
   //------------------------------------------------------------------------------
   static void checkObjImport(MainWindow &aWindow)
   {
      QTemporaryDir tDir;
      QFile tFile(tDir.filePath("assembly.obj"));
      require(tFile.open(QIODevice::WriteOnly), "Create OBJ fixture");
      tFile.write("# Units: cm\nv 0 0 0\nv 1 0 0\nv 0 1 0\nv 2 0 0\nv 3 0 0\nv 2 1 0\nv 900 0 0\n"
                  "o part1\nf 1 2 3\no part2\nf 4 5 6\n");
      tFile.close();
      const QString tPrevious = aWindow.mProject.mPath;
      QTimer tPrompt;
      QObject::connect(&tPrompt, &QTimer::timeout, cancelSizing);
      tPrompt.start(50);
      aWindow.openProject(tFile.fileName());
      waitForIdle(aWindow);
      require(aWindow.mProject.mPath == tPrevious, "Cancel replaced current project");
      tPrompt.disconnect();
      QObject::connect(&tPrompt, &QTimer::timeout, applySizing);
      aWindow.openProject(tFile.fileName());
      waitForIdle(aWindow);
      tPrompt.stop();
      const Project &tModel = aWindow.mProject;
      require(tModel.mFormat == Project::Wavefront && tModel.mScene.mFaces.size() == 2, "OBJ load");
      require(tModel.mScene.mFaces.first().mB.x() == 40 && tModel.mScene.mFaces.last().mA.x() == 80,
              "Uniform part spacing or unused vertex bounds");
      tModel.save(tModel.suggestedName(), {{1, 1}}, {{1, Qt::red}});
      const Project tSaved = Project::load(tModel.suggestedName());
      require(tSaved.mScene.mFaces.last().mB.x() == 120 && tSaved.mScene.mFaces.first().mC.y() == 40,
              "Prusa scaled dimensions");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Confirm the mapped-only controls never rewrite the loaded project.
    *
    * @param aWindow Main window after opening the initial project.
    */
   //------------------------------------------------------------------------------
   static void checkPreviewControls(MainWindow &aWindow)
   {
      const double tHeight = aWindow.mProject.mOptics.mHeight;
      const Mapping tBefore = aWindow.mComparison->mapping();
      const int tIndex = aWindow.mComparison->history().index();
      require(!aWindow.mLayerHeight->isEnabled() && aWindow.mBuildAxis->currentText() == "Z",
              "Default preview settings");
      require(qAbs(aWindow.mLayerHeight->value() - (tHeight > 0 ? tHeight : .15)) < .001, "Layer height source");
      aWindow.mRenderMode->setCurrentIndex(1);
      require(aWindow.mLayerHeight->isEnabled() && aWindow.mBuildAxis->isEnabled(), "Missing layer controls");
      aWindow.mLayerHeight->setValue(.20);
      aWindow.mBuildAxis->setCurrentIndex(1);
      aWindow.mRenderMode->setCurrentIndex(2);
      pump(25);
      aWindow.mRenderMode->setCurrentIndex(0);
      require(tHeight == aWindow.mProject.mOptics.mHeight && tBefore == aWindow.mComparison->mapping() &&
                  tIndex == aWindow.mComparison->history().index(), "Preview changed underlying mapping");
   }

   /** Change two tools in one dialog and exclude the first from automatic mapping. */
   static void fillFilaments()
   {
      QDialog *tDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      if (!tDialog)
      {
         return;
      }
      tDialog->findChild<QComboBox *>("brand")->setEditText("Example");
      tDialog->findChild<QCheckBox *>()->setChecked(false);
      tDialog->findChild<QListWidget *>("spools")->setCurrentRow(1);
      tDialog->findChild<QComboBox *>("finish")->setEditText("Silk");
      tDialog->findChild<QPushButton *>("applyFilaments")->click();
   }
   /** Verify Apply, Cancel, history, and masked physical and virtual candidates. */
   static void checkFilaments(MainWindow &aWindow)
   {
      Comparison *tView = aWindow.mComparison;
      const PrinterProfiles tBefore = tView->profiles();
      const int tHistory = tView->history().index();
      QTimer::singleShot(100, fillFilaments);
      aWindow.editFilaments();
      const PrinterProfiles tAfter = tView->profiles();
      const QJsonObject tTools = tAfter.mPrinters.at(tAfter.mActive).mFilaments;
      require(tTools.value("1").toObject().value("brand") == "Example" &&
                  tTools.value("2").toObject().value("finish") == "Silk",
              "Filament edits lost");
      aWindow.undoEdit();
      require(tView->profiles() == tBefore, "Undo filament changes");
      aWindow.redoEdit();
      require(tView->profiles() == tAfter, "Redo filament changes");
      QTimer::singleShot(60, rejectDialog);
      aWindow.editFilaments();
      require(tView->history().index() == tHistory + 1, "Cancel modified history");
      tView->autoMatch(aWindow.mProject, Palette{{1, aWindow.rack().value(1)}}, ColorMix::Mode::Physical);
      require(tView->mapping().value(1) > 1, "Excluded direct match");
      tView->resetAndMatch(aWindow.mProject, ColorMix::Mode::All);
      for (const QJsonValue &tMix : tView->mixes())
      {
         for (const QJsonValue &tPart : tMix.toObject().value("components").toArray())
         {
            require(tPart.toObject().value("extruder").toInt() != 1, "Excluded spool used for blend");
         }
      }
      tView->history().setIndex(tHistory);
   }
   /**
    * Wait for completion of the file worker and preview refresh.
    * @param aWindow Main window under test.
    */
   static void waitForIdle(MainWindow &aWindow)
   {
      QElapsedTimer tClock;
      tClock.start();
      while (aWindow.mBusy && tClock.elapsed() < 20000)
      {
         pump(10);
      }
      require(!aWindow.mBusy, "Background operation timed out");
   }

   /**
    * Exercise assignment controls and the shared undo stack.
    * @param aWindow Main window under test.
    */
   static void checkMapping(MainWindow &aWindow)
   {
      Comparison *tView = aWindow.mComparison;
      const Mapping tBefore = tView->mapping();
      const int tId = aWindow.mSourceTools.first().mNumber;
      const int tNew = tBefore.value(tId) == 2 ? 3 : 2;
      aWindow.mSourceTools.first().mSlotLabel->click();
      aWindow.mPrinterTools.at(tNew - 1).mSlotLabel->click();
      require(tView->mapping().value(tId) == tNew, "Spool click");
      aWindow.undoEdit();
      require(tBefore == tView->mapping(), "Undo spool assignment");
      aWindow.redoEdit();
      require(tView->mapping().value(tId) == tNew, "Redo spool assignment");
      QComboBox *tCombo = aWindow.mSourceTools.first().mTargetCombo;
      tCombo->setCurrentIndex(3);
      require(tView->mapping().value(tId) == 4, "Dropdown assignment");
      QWheelEvent tWheel(QPointF(), QPointF(), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                         Qt::NoScrollPhase, false);
      QApplication::sendEvent(tCombo, &tWheel);
      require(tView->mapping().value(tId) == 4, "Wheel changed mapping");
      tView->setPanMode(true);
      tView->zoomIn();
      QApplication::sendEvent(tView, &tWheel);
      pump(250);
      QMouseEvent tDouble(QEvent::MouseButtonDblClick, QPointF(), QPointF(), Qt::LeftButton, Qt::LeftButton,
                          Qt::NoModifier);
      QApplication::sendEvent(tView, &tDouble);
      aWindow.mExpand->click();
      aWindow.mExpand->click();
      pump(250);
      require(!aWindow.grab().isNull(), "Window paint");
      aWindow.resetParts();
      tView->changeColor(tId, false, Qt::magenta);
      aWindow.restoreAuthorColors();
      if (aWindow.mProject.mColors.value(tId).isValid())
      {
         require(tView->sourceColors().value(tId) == aWindow.mProject.mColors.value(tId), "Author color restore");
      }
      aWindow.mMatchMode->setCurrentIndex(2);
      aWindow.mMatchMode->setCurrentIndex(0);
      require(tView->mixes().isEmpty(), "Physical mode retained virtual tools");
      aWindow.mMatchMode->setCurrentIndex(1);
      aWindow.mAutoMatchBtn->click();
      require(!tView->mapping().values().contains(0), "Incomplete match");
      aWindow.resetMapping();
   }

   /**
    * Check profile switching and cancellation of settings dialogs.
    * @param aWindow Main window under test.
    */
   static void checkDialogs(MainWindow &aWindow)
   {
      QTimer::singleShot(40, acceptDialog);
      aWindow.manageProfile(aWindow.mDuplicateProfile);
      require(aWindow.mProfile->count() == 2, "Duplicate from main window");
      require(aWindow.mWipeTower->count() == 3, "Tower choices");
      aWindow.mWipeTower->setCurrentIndex(2);
      require(aWindow.mComparison->profiles().mPrinters.at(1).mTowerMode == WipeTowerMode::Disabled,
              "Tower stored on duplicate");
      aWindow.mComparison->history().undo();
      require(aWindow.mWipeTower->currentIndex() == 0, "Undo tower option");
      aWindow.mComparison->history().redo();
      require(aWindow.mWipeTower->currentIndex() == 2, "Redo tower option");
      aWindow.mProfile->activated(0);
      require(aWindow.mWipeTower->currentIndex() == 0, "Original tower option");
      require(aWindow.mComparison->profiles().mActive == 0, "Profile switch");
      require(aWindow.originalMixTip(-1).isEmpty(), "Invalid virtual tool tooltip");
      const Mapping tBefore = aWindow.mComparison->mapping();
      QTimer::singleShot(40, rejectDialog);
      aWindow.mSourceTools.first().mColorBtn->click();
      QTimer::singleShot(40, rejectDialog);
      aWindow.mPrinterTools.first().mColorBtn->click();
      QTimer::singleShot(40, rejectDialog);
      aWindow.transferProfiles(aWindow.mExportAll);
      QTimer::singleShot(40, rejectDialog);
      aWindow.linkedPart();
      QTimer::singleShot(40, rejectDialog);
      aWindow.showFileColors();
      QTimer::singleShot(40, rejectDialog);
      aWindow.editMixes();
      QTimer::singleShot(40, rejectDialog);
      aWindow.editSetup();
      QTimer::singleShot(40, rejectDialog);
      aWindow.chooseTarget();
      QTimer::singleShot(120, rejectDialog);
      aWindow.browseInputFile();
      require(tBefore == aWindow.mComparison->mapping(), "Cancel modified assignments");
      QTimer::singleShot(40, rejectDialog);
      aWindow.showAbout();
      pump(100);
   }

   /**
    * Verify navigation keeps the current mapping and its undo history.
    * @param aWindow Main window under test.
    */
   static void checkWorkflow(MainWindow &aWindow)
   {
      typedef MainWindow::Stage Stage;
      require(!QApplication::windowIcon().pixmap(32, 32).isNull(), "Application icon loads");
      require(!aWindow.windowIcon().pixmap(64, 64).isNull(), "Window inherits application icon");
      Comparison *tView = aWindow.mComparison;
      const Mapping tOriginal = tView->mapping();
      const int tHistory = tView->history().index();
      require(aWindow.mStage == Stage::Mapping && aWindow.mScope->isVisible(), "Mapping after load");
      aWindow.mPrinterStep->click();
      require(aWindow.mStage == Stage::Printer && aWindow.mProfile->isVisible() && !aWindow.mMappingPanel->isVisible(),
              "Printer panel");
      aWindow.mNext->click();
      require(aWindow.mStage == Stage::Mapping && aWindow.mRackPanel->isVisible(), "Return to mapping");
      aWindow.mNext->click();
      require(aWindow.mStage == Stage::Review && aWindow.mProcessBtn->isVisible() && !aWindow.mRackPanel->isVisible() &&
                  aWindow.mAssignments->rowCount() == aWindow.mSourceTools.size(),
              "Review panel");
      aWindow.mMappingStep->click();
      require(tOriginal == tView->mapping() && tHistory == tView->history().index(), "Navigation changed history");
      Mapping tIncomplete = tOriginal;
      tIncomplete[aWindow.mSourceTools.first().mNumber] = 0;
      tView->changeMapping(tIncomplete, "Clear assignment");
      aWindow.mReviewStep->click();
      require(aWindow.mStage == Stage::Mapping && !aWindow.mProcessBtn->isVisible(),
              "Review accepted incomplete mapping");
      aWindow.undoEdit();
      require(tOriginal == tView->mapping(), "Recover incomplete assignment");
   }

   /**
    * Check save, drop cancellation and noncontiguous plate switching.
    * @param aWindow Main window under test.
    */
   static void checkFiles(MainWindow &aWindow)
   {
      QTemporaryDir tFolder;
      require(tFolder.isValid(), "Temporary folder");
      MainWindow::rememberDirectory("dialogs/saveDirectory", tFolder.filePath("example.3mf"));
      aWindow.autoMatchClosestColors();
      checkWorkflow(aWindow);
      aWindow.mReviewStep->click();
      require(aWindow.mProcessBtn->isEnabled(), "Save disabled after review");
      QTimer::singleShot(150, acceptDialog);
      aWindow.mProcessBtn->click();
      waitForIdle(aWindow);
      const QString tOutput = tFolder.filePath("ColorBars_mapped.3mf");
      require(QFileInfo::exists(tOutput) && aWindow.mProgress->value() == 100, "Save missing or unfinished");
      const Project tSaved = Project::load(tOutput);
      require(tSaved.mScene.mFaces.size() == aWindow.mProject.mScene.mFaces.size(), "Saved geometry changed");
      const QString tPath = QApplication::arguments().at(1);
      QMimeData tData;
      tData.setUrls({QUrl::fromLocalFile(tPath)});
      QDragEnterEvent tDrag(QPoint(), Qt::CopyAction, &tData, Qt::LeftButton, Qt::NoModifier);
      aWindow.dragEnterEvent(&tDrag);
      require(tDrag.isAccepted(), "Rejected valid project");
      QDropEvent tDrop(QPointF(), Qt::CopyAction, &tData, Qt::LeftButton, Qt::NoModifier);
      aWindow.dropEvent(&tDrop);
      aWindow.cancelOperation();
      waitForIdle(aWindow);
      require(tDrop.isAccepted() && !aWindow.mSourceTools.isEmpty(), "Cancellation lost previous document");
      QTimer tChoose;
      QObject::connect(&tChoose, &QTimer::timeout, choosePair);
      tChoose.start(350);
      aWindow.openProject(QFileInfo(tPath).dir().filePath("Plates.3mf"));
      waitForIdle(aWindow);
      tChoose.stop();
      require(aWindow.mProject.mPlate == 4 && aWindow.mProject.mScene.mFaces.size() == 2, "Plate ID vs row");
      aWindow.switchPlate(aWindow.mPlateButton->menu()->actions().first());
      waitForIdle(aWindow);
      require(aWindow.mProject.mPlate == 1 && aWindow.mProject.mScene.mFaces.size() == 1, "Plate switch");
   }

public:
   /**
    * Exercise the main window during the application event loop.
    */
   static void run()
   {
      try
      {
         for (QWidget *tWidget : QApplication::topLevelWidgets())
         {
            MainWindow *tWindow = dynamic_cast<MainWindow *>(tWidget);
            if (tWindow)
            {
               waitForIdle(*tWindow);
               require(!tWindow->mSourceTools.isEmpty() && tWindow->mProgress->value() == 100, "Load and first frame");
               QSettings tSettings(QSettings::IniFormat, QSettings::UserScope, "Salt City Software", MAPPER_APP_NAME);
               require(tSettings.value("migration/settingsV1").toBool() &&
                           tSettings.value("dialogs/openDirectory").toString() ==
                               QDir::cleanPath(QFileInfo(tSettings.fileName()).absolutePath() + "/.."),
                       "Settings migration");
               checkPreviewControls(*tWindow);
               checkColorRow();
               checkSetup(tWindow->mComparison->profiles());
               checkMixes(tWindow->rack());
               checkFilaments(*tWindow);
               checkMapping(*tWindow);
               checkDialogs(*tWindow);
               checkFiles(*tWindow);
               checkSizingControls();
               checkObjImport(*tWindow);
               tWindow->close();
               QApplication::exit(0);
               return;
            }
         }
         throw std::runtime_error("Main window missing");
      }
      catch (const std::exception &aError)
      {
         std::cerr << aError.what() << std::endl;
         QApplication::exit(1);
      }
   }
};

/** Install a private settings store before the application reads the user's profiles. */
void startTests()
{
   static QTemporaryDir tStorage;
   if (!tStorage.isValid())
   {
      qFatal("Cannot isolate test preferences");
   }
   QSettings::setDefaultFormat(QSettings::IniFormat);
   QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tStorage.path());
   QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, tStorage.path());
   QSettings tOld(QSettings::IniFormat, QSettings::UserScope, "PrusaTools", "CoreOneIndx8ColorMapper");
   tOld.setValue("dialogs/openDirectory", tStorage.path());
   tOld.sync();
   QTimer::singleShot(100, WindowTests::run);
}
Q_COREAPP_STARTUP_FUNCTION(startTests)
} // namespace ColorMapper

// UNCLASSIFIED

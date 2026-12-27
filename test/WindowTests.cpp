// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file WindowTests.cpp
 * @brief Exercise the workflow through Qt widgets and dialogs.
 * @date 2026-12-25
 *
 * @details Temporary preferences and queued dialog responses let the event loop drive the same actions
 *    as an interactive session.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
//------------------------------------------------------------------------------
/**
 * @brief Stop the interaction sequence when a control violates its contract.
 *
 * @details Throw on failure so the event-loop harness can terminate with an error code.
 *
 * @param aCondition Expected condition.
 * @param aMessage Failure diagnostic.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void require(bool aCondition, const char *aMessage)
{
   if (!aCondition)
   {
      throw std::runtime_error(aMessage);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Process queued events while a worker or timer is active.
 *
 * @details Process queued events between simulated actions so pending widget changes become
 *    observable.
 *
 * @param aMilliseconds Minimum wait in milliseconds.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Simulate a user click.
 *
 * @details Locate the requested action by its visible caption before activating it.
 *
 * @param aParent Widget containing the requested control.
 * @param aText Button caption.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Cancel the active modal dialog.
 *
 * @details Run inside the nested dialog loop to simulate cancellation.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void rejectDialog()
{
   QDialog *tDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
   if (tDialog)
   {
      tDialog->reject();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Accept the current dialog as a user would.
 *
 * @details The response is queued before opening the modal editor.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void acceptDialog()
{
   QDialog *tDialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
   if (tDialog)
   {
      tDialog->accept();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Enter a distinct name for the temporary printer.
 *
 * @details Enter the fixture name through the actual profile prompt.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void nameProfile()
{
   QInputDialog *tName = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
   if (tName)
   {
      tName->setTextValue("Studio");
      tName->accept();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Confirm removal from the isolated test profile collection.
 *
 * @details Acknowledge the confirmation only after the modal question is visible.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void confirmDeletion()
{
   QMessageBox *tBox = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
   if (tBox && tBox->button(QMessageBox::Yes))
   {
      tBox->button(QMessageBox::Yes)->click();
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Select the second occupied plate after both thumbnails finish.
 *
 * @details Choose the component pair through the editor rather than mutating the recipe directly.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Test color validation, author reset and a canceled pick without writing preferences.
 *
 * @details Exercise the editable text and the displayed swatch as a single control.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Verify profile editing and palette preservation.
 *
 * @details The setup dialog owns a draft so canceling can be compared with the original collection.
 *
 * @param aProfiles Initial printer collection.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Verify adding and removing one blend preserves existing recipes.
 *
 * @details Use the physical rack to supply valid component IDs to the recipe editor.
 *
 * @param aRack Loaded filament colors.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Exercise the workflow through Qt widgets and dialogs.
 *
 * @details The harness enters the live event loop and uses the same actions as the application window.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class WindowTests
{
   //------------------------------------------------------------------------------
   /**
    * @brief Exercise all axes, unit overrides, reset and a planar model.
    *
    * @details A single size edit should maintain the model's physical proportions.
    *
    * @param None.
    *
    * @return None.
    */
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
      // Suggest the long Y axis for a solid bottle, with a user override.
      ObjSizeDialog tTall(ObjSize{QVector3D(.070407f, .15f, .027108f), QString()}, "tall.obj", nullptr);
      require(tTall.yUp(), "Tall OBJ orientation");
      tTall.findChild<QCheckBox *>("objYUp")->click();
      require(!tTall.yUp() && tTall.scale() == 1000, "Orientation changed the scale");
      ObjSizeDialog tFlat(ObjSize{QVector3D(10, 0, 50), "cm"}, "sheet.obj", nullptr);
      require(!tFlat.findChild<QDoubleSpinBox *>("sizeY")->isEnabled() && tFlat.scale() == 10, "Flat axis");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Reject the active OBJ size dialog to verify cancellation.
    *
    * @details Release the waiting file operation when the user declines the proposed size.
    *
    * @param None.
    *
    * @return None.
    */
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
   /**
    * @brief Resize the full assembly to 120 mm along X and import.
    *
    * @details Commit the selected scale through the dialog's normal acceptance path.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void applySizing()
   {
      ObjSizeDialog *tDialog = dynamic_cast<ObjSizeDialog *>(QApplication::activeModalWidget());
      if (tDialog)
      {
         tDialog->findChild<QCheckBox *>("objYUp")->setChecked(true);
         tDialog->findChild<QDoubleSpinBox *>("sizeX")->setValue(120);
         tDialog->findChild<QPushButton *>("import")->click();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Check the asynchronous import dialog and saved coordinates.
    *
    * @details Wait for asynchronous import before inspecting the installed project.
    *
    * @param aWindow Window with a previously loaded project.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void checkObjImport(MainWindow &aWindow)
   {
      // Keep temporary files scoped to this operation so failures also clean them up.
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
      require(tSaved.mScene.mFaces.last().mB.x() == 120 && tSaved.mScene.mFaces.first().mC.z() == 40 &&
                  tModel.mScene.mFaces.first().mC.z() == 40,
              "Prusa scaled dimensions");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Confirm the mapped-only controls never rewrite the loaded project.
    *
    * @details Changing the appearance should not change the assignments that will be saved.
    *
    * @param aWindow Main window after opening the initial project.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void checkPreviewControls(MainWindow &aWindow)
   {
      const double tHeight = aWindow.mProject.mOptics.mHeight;
      const Mapping tBefore = aWindow.mComparison->mapping();
      const int tIndex = aWindow.mComparison->history().index();
      require(aWindow.mBuildAxis->count() == 5 && aWindow.mBuildAxis->currentIndex() == 1 &&
                  aWindow.mBuildAxis->currentData().toInt() == 2 &&
                  qAbs(aWindow.mLayerHeight->value() - (tHeight > 0 ? tHeight : .15)) < .001,
              "Default preview must simulate printing along Z at print scale");
      aWindow.mBuildAxis->setCurrentIndex(0);
      require(aWindow.mBuildAxis->currentData().toInt() == Comparison::BestAppearance &&
                  aWindow.mLayerHeight->value() == 10.0, "Best appearance lost its display height");
      for (QComboBox *tBox : {aWindow.mRenderMode, aWindow.mMatchMode})
      {
         require(tBox->minimumHeight() >= 40, "Mode control is too small");
         for (int tI = 0; tI < tBox->count(); ++tI)
         {
            require(!tBox->itemIcon(tI).isNull() &&
                        !tBox->itemData(tI, Qt::AccessibleDescriptionRole).toString().isEmpty(),
                    "Missing mode illustration or explanation");
         }
      }
      aWindow.beginAssignment(aWindow.mSourceTools.first().mNumber);
      aWindow.mPartOnly->click();
      require(!aWindow.mPendingSource && aWindow.mPrinterGroup->text().contains("outlined"),
              "Part scope retained a whole-tool assignment");
      aWindow.findChild<QPushButton *>("allMatchingParts")->click();
      aWindow.mRenderMode->setCurrentIndex(1);
      require(aWindow.mLayerHeight->isEnabled() && aWindow.mBuildAxis->isEnabled(), "Missing layer controls");
      aWindow.mLayerHeight->setValue(.20);
      aWindow.mBuildAxis->setCurrentIndex(1);
      require(aWindow.mBuildAxis->currentData().toInt() == 2 &&
                  qAbs(aWindow.mLayerHeight->value() - (tHeight > 0 ? tHeight : .15)) < .001 &&
                  aWindow.mLayerHeight->isEnabled() == (tHeight <= 0), "Wrong print-scale settings");
      if (tHeight <= 0)
      {
         aWindow.mLayerHeight->setValue(.12);
      }
      for (int tAxis = 0; tAxis < 3; ++tAxis)
      {
         aWindow.mBuildAxis->setCurrentIndex(tAxis + 2);
         require(aWindow.mBuildAxis->currentData().toInt() == tAxis && aWindow.mLayerHeight->value() == .20,
                 "Manual axis or display thickness lost");
      }
      aWindow.mBuildAxis->setCurrentIndex(1);
      require(qAbs(aWindow.mLayerHeight->value() - (tHeight > 0 ? tHeight : .12)) < .001,
              "Simulation height lost");
      aWindow.mBuildAxis->setCurrentIndex(0);
      aWindow.mRenderMode->setCurrentIndex(2);
      pump(25);
      aWindow.mRenderMode->setCurrentIndex(0);
      require(tHeight == aWindow.mProject.mOptics.mHeight && tBefore == aWindow.mComparison->mapping() &&
                  tIndex == aWindow.mComparison->history().index(), "Preview changed underlying mapping");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Change two tools in one dialog and exclude the first from automatic mapping.
    *
    * @details Populate a material record in the active modal dialog.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

   //------------------------------------------------------------------------------
   /**
    * @brief Verify Apply, Cancel, history, and masked physical and virtual candidates.
    *
    * @details Compare the saved rack before and after history navigation.
    *
    * @param aWindow Window containing the controls under test.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

   //------------------------------------------------------------------------------
   /**
    * @brief Wait for completion of the file worker and preview refresh.
    *
    * @details Bound the wait so a missed completion signal becomes a failed test.
    *
    * @param aWindow Main window under test.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

   //------------------------------------------------------------------------------
   /**
    * @brief Exercise assignment controls and the shared undo stack.
    *
    * @details Simulate selection and editing through the same controls the user operates.
    *
    * @param aWindow Main window under test.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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
      // Exercise navigation before checking that the local edit still applies.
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

   //------------------------------------------------------------------------------
   /**
    * @brief Check profile switching and cancellation of settings dialogs.
    *
    * @details Queue dialog responses before invoking actions that enter a nested event loop.
    *
    * @param aWindow Main window under test.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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
      // Verify that profile-specific tower settings participate in history.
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
      QTimer::singleShot(40, checkPicker);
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
      QTimer::singleShot(120, checkPicker);
      aWindow.browseInputFile();
      require(tBefore == aWindow.mComparison->mapping(), "Cancel modified assignments");
      QTimer::singleShot(40, rejectDialog);
      aWindow.showAbout();
      pump(100);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Verify navigation keeps the current mapping and its undo history.
    *
    * @details Check which panels and navigation controls are active after each transition.
    *
    * @param aWindow Main window under test.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the active picker during offscreen tests.
    *
    * @details Offscreen Qt supplies widgets. Check that the application still
    *    permits a native dialog on desktops that provide one.
    *
    * @param None.
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void checkPicker()
   {
      QFileDialog *tDialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
      if (!tDialog || tDialog->testOption(QFileDialog::DontUseNativeDialog) || tDialog->proxyModel())
      {
         qFatal("Expected a system file picker without a custom proxy");
      }
      const QString tFilter = tDialog->selectedNameFilter();
      if (tDialog->acceptMode() == QFileDialog::AcceptOpen)
      {
         if (!tFilter.contains("*.3mf") || !tFilter.contains("*.obj"))
         {
            qFatal("Missing model filters");
         }
         tDialog->reject();
      }
      else if (tDialog->defaultSuffix() == "json")
      {
         if (!tFilter.contains("*.json"))
         {
            qFatal("Missing profile filter");
         }
         tDialog->reject();
      }
      else
      {
         if (!tFilter.contains("*.3mf") || tFilter.contains("*.obj") || tDialog->defaultSuffix() != "3mf")
         {
            qFatal("Incorrect project export filter");
         }
         static_cast<QDialog *>(tDialog)->accept();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Check save, drop cancellation and noncontiguous plate switching.
    *
    * @details Run file operations on isolated paths so the supplied test model stays unchanged.
    *
    * @param aWindow Main window under test.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   static void checkFiles(MainWindow &aWindow)
   {
      // Keep temporary files scoped to this operation so failures also clean them up.
      QTemporaryDir tFolder;
      require(tFolder.isValid(), "Temporary folder");
      MainWindow::rememberDirectory("dialogs/saveDirectory", tFolder.filePath("example.3mf"));
      aWindow.autoMatchClosestColors();
      checkWorkflow(aWindow);
      aWindow.mReviewStep->click();
      require(aWindow.mProcessBtn->isEnabled(), "Save disabled after review");
      QTimer::singleShot(150, checkPicker);
      aWindow.mProcessBtn->click();
      waitForIdle(aWindow);
      const QString tOutput = tFolder.filePath("ColorBars_mapped.3mf");
      require(QFileInfo::exists(tOutput) && aWindow.mProgress->value() == 100, "Save missing or unfinished");
      require(aWindow.mStage == MainWindow::Stage::Review && aWindow.mProcessBtn->isVisible() &&
                  aWindow.mProcessBtn->isEnabled() && !aWindow.mSaving &&
                  aWindow.mStatusLabel->text().contains("PrusaSlicer"), "Missing post-save review or layer advice");
      const Project tSaved = Project::load(tOutput);
      require(tSaved.mOptics.mHeight == aWindow.mProject.mOptics.mHeight, "Preview thickness leaked into export");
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
   //------------------------------------------------------------------------------
   /**
    * @brief Exercise the main window during the application event loop.
    *
    * @details Locate the live window after startup and translate a thrown diagnostic into a test
    *    failure.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Install a private settings store before the application reads the user's profiles.
 *
 * @details Redirect settings before the window reads the user's preferences.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void startTests()
{
   static QTemporaryDir tStorage;
   if (!tStorage.isValid())
   {
      qFatal("Cannot isolate test preferences");
   }
   QSettings::setDefaultFormat(QSettings::IniFormat);
   // Isolate the test settings from the operator’s normal printer profiles.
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

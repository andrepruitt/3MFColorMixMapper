// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PreviewTests.cpp
 * @brief Test rendering, picking, color matching and edit history.
 * @date 2026-12-25
 *
 * @details The tests pair known geometry with screen samples and simulated input so a visible color
 *    can be checked against its underlying assignment.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "ColorMix.hpp"
#include "Studio.hpp"
#include "MixDialog.hpp"
#include "Comparison.hpp"
#include "TargetPicker.hpp"
#include "PrinterButton.hpp"
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Determine whether the selected test requires a GPU backend.
 *
 * @details A required backend must actually render rather than silently fall back to software.
 *
 * @param None.
 *
 * @return True if CPU fallback is a failure.
 */
//------------------------------------------------------------------------------
bool gpuRequired()
{
   return qEnvironmentVariableIntValue("INDX_REQUIRE_METAL") || qEnvironmentVariableIntValue("INDX_REQUIRE_D3D11") ||
          qEnvironmentVariableIntValue("INDX_REQUIRE_OPENGL");
}

//------------------------------------------------------------------------------
/**
 * @brief Observer used to count completed preview paints.
 *
 * @details Queued paint notifications allow the test to distinguish a requested update from a
 *    completed frame.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class PaintCounter : public QObject
{
public:
   int mCount = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Count a completed paint notification.
    *
    * @details Count paint notifications independently of the requested redraws.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void record()
   {
      ++mCount;
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Fail the test when an expectation is violated.
 *
 * @details Preserve a useful diagnostic in optimized builds where ordinary assertions may be disabled.
 *
 * @param aOk Expected condition.
 * @param aDescription Failure diagnostic.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void check(bool aOk, const char *aDescription)
{
   if (!aOk)
   {
      throw std::runtime_error(aDescription);
   }
}
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)

//------------------------------------------------------------------------------
/**
 * @brief Odd width exercises padded readback.
 *
 * @details The upper triangle is closer to the eye. A vertically inverted image or incorrect depth
 *    test fails here. Overlapping samples distinguish the frontmost triangle from submission order.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkGpuDepth()
{
   PreviewGpu tGpu;
   const QVector3D tRight(1, 0, 0), tUp(0, 1, 0), tEye(0, 0, 1);
   const QSize tSize(67, 41);
   QVector<quint32> tPixels(67 * 41);
   QVector<Face> tFaces;
   tFaces.append(Face{QVector3D(-1, -1, 0), QVector3D(1, -1, 0), QVector3D(-1, 1, 0), 1, 1, 1});
   tFaces.append(Face{QVector3D(-1, 0, 1), QVector3D(0, 0, 1), QVector3D(-1, 1, 1), 2, 2, 1});
   check(tGpu.draw(tFaces, tSize, QVector3D(), tRight, tUp, tEye, tEye, 16, 33, 20, 2, tPixels.data()),
         "GPU initialization or drawing failed");
   check((tPixels.at(15 * 67 + 21) >> 8) == 2, "GPU front face");
   check((tPixels.at(26 * 67 + 21) >> 8) == 1, "GPU lower face");
   check(tPixels.at(20 * 67 + 60) == 0, "GPU background");

   // Exercise a second mesh upload beyond the 4096-face batch boundary.
   tGpu.clearMesh();
   const Face tBack = tFaces.at(0), tFront = tFaces.at(1);
   tFaces.fill(tBack, 4096);
   tFaces.append(tFront);
   tPixels.resize(73 * 43);
   check(tGpu.draw(tFaces, QSize(73, 43), QVector3D(), tRight, tUp, tEye, tEye, 16, 33, 20, 2, tPixels.data()),
         "GPU resize or mesh replacement failed");
   check((tPixels.at(15 * 73 + 21) >> 8) == 4097, "GPU high face ID");
   check((tPixels.at(26 * 73 + 21) >> 8) == 1, "GPU depth tie");
}
#endif

//------------------------------------------------------------------------------
/**
 * @brief Five original spools and four virtual shades from the fish regression.
 *
 * @details Compare imported swatches and their remapped recipes using the target printer's physical
 *    palette.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkFishBlends()
{
   Project tFish;
   tFish.mColors = {
       {1, QColor("#FF8000")}, {2, Qt::black}, {3, Qt::white}, {4, QColor("#00FF00")}, {5, QColor("#800000")}};
   const QStringList tSwatches{"#c94700", "#9d2100", "#009700", "#1f4700"};
   const QStringList tLabels{"Red", "Maroon", "Green", "Forest"};
   for (int tI = 0; tI < 4; ++tI)
   {
      const double tRatio = tI % 2 ? 0.5 : 0.75;
      const QJsonArray tParts{QJsonObject{{"extruder", tI < 2 ? 1 : 4}, {"ratio", tRatio}},
                              QJsonObject{{"extruder", 5}, {"ratio", 1 - tRatio}}};
      QJsonObject tMix{{"id", 6 + tI}, {"color", tSwatches.at(tI)}, {"kind", "fullspectrum"}, {"components", tParts}};
      tFish.mColors[6 + tI] = QColor(tSwatches.at(tI));
      check(ColorMix::preview(tMix, tFish.mColors) == tFish.mColors.value(6 + tI), "original blend prediction");
      tFish.mMixes.append(tMix);
   }
   // Recreate the target rack independently of the source fish palette.
   const Palette tRack{{1, Qt::black}, {2, Qt::blue},   {3, Qt::yellow},        {4, Qt::red},
                       {5, Qt::cyan},  {6, Qt::yellow}, {7, QColor("#D9B88A")}, {8, Qt::white}};
   Comparison tView(nullptr);
   tView.initializeMixes(tFish.mMixes);
   tView.setColors(tFish.mColors, tRack, Mapping());
   tView.autoMatch(tFish, tFish.mColors, ColorMix::Mode::Needed);
   const QJsonArray tFitted = tView.mixes();
   const Mapping tMap = tView.mapping();
   check(tFitted.size() == 7 && ColorMix::valid(tFitted, 8), "four fitted blends");
   for (int tI = 0; tI < 4; ++tI)
   {
      const QColor tMatch = ColorMix::preview(tFitted.at(tI).toObject(), tRack);
      check(tMap.value(tI + 6) == tI + 9 && Studio::colorName(tMatch) == tLabels.at(tI),
            "source virtual mapped to corresponding fitted recipe");
   }
   tView.autoMatch(tFish, tFish.mColors, ColorMix::Mode::Needed);
   check(tView.history().count() == 1, "repeat match is stable");
   tView.history().undo();
   check(tView.mixes() == tFish.mMixes && tView.mapping().isEmpty(), "undo blend and map together");
   tView.history().redo();
   check(tView.mixes() == tFitted && tView.mapping() == tMap, "redo fitted blends");
   const QString tOrange =
       Studio::mixTip(tFitted.at(4).toObject(), tRack, 5, 13, ColorMix::preview(tFitted.at(4).toObject(), tRack));
   check(tOrange.contains("Printer V5 (T13)") && tOrange.contains("T3  Yellow  #FFFF00    55%") &&
             tOrange.contains("T4  Red  #FF0000    40%") && tOrange.contains("T8  White  #FFFFFF    5%"),
         "fish orange hover shows exact spool numbers and ratios");
   MixDialog tEditor(nullptr, tRack, tFitted);
   bool tFoundOrange = false;
   for (QComboBox *tBox : tEditor.findChildren<QComboBox *>())
   {
      if (tBox->itemData(4, Qt::ToolTipRole).toString() == tOrange)
      {
         tBox->setCurrentIndex(4);
         tFoundOrange = tBox->toolTip() == tOrange;
      }
   }
   check(tFoundOrange, "editor recipe tooltip follows selection");
   QJsonObject tTestMix = tFish.mMixes.at(0).toObject();
   tTestMix["components"] =
       QJsonArray{QJsonObject{{"extruder", 1}, {"ratio", 2}}, QJsonObject{{"extruder", 5}, {"ratio", 1}}};
   const QString tRelative = Studio::mixTip(tTestMix, tFish.mColors, 1, 6, tFish.mColors.value(6), true);
   check(tRelative.contains("Original V1") && tRelative.contains("66.67%") && tRelative.contains("33.33%"),
         "normalize relative weights");
   tTestMix["kind"] = "gradient";
   tTestMix["components"] =
       QJsonArray{QJsonObject{{"extruder", 1}, {"position", 0}}, QJsonObject{{"extruder", 5}, {"position", 1}}};
   const QString tStops = Studio::mixTip(tTestMix, tFish.mColors, 1, 6, tFish.mColors.value(6), true);
   check(tStops.contains("gradient height") && tStops.contains("100%"), "gradient stop heights");
   check(tMap.value(1) == 13 && tMap.value(4) == 14 && tMap.value(5) == 15, "missing physical shades");
   check(tMap.value(2) == 1 && tMap.value(3) == 8, "keep exact black and white");
   tView.autoMatch(tFish, tFish.mColors, ColorMix::Mode::Physical);
   check(tView.mixes().isEmpty(), "remove all virtual tools");
   for (int tTool : tView.mapping())
   {
      check(tTool >= 1 && tTool <= 8, "physical tool range");
   }
   // Exercise a second matching policy against the same source colors.
   tView.autoMatch(tFish, tFish.mColors, ColorMix::Mode::All);
   for (int tTool : tView.mapping())
   {
      check(tTool > 8 && tTool <= 8 + tView.mixes().size(), "force all virtual");
   }
   tView.history().undo();
   check(tView.mixes().isEmpty(), "restore physical only");
   tView.history().undo();
   check(tView.mixes() == tFitted && tView.mapping() == tMap, "restore needed mode");
   QJsonObject tCustom = tFish.mMixes.at(0).toObject();
   tCustom.remove("id");
   const QJsonArray tManual{tCustom};
   check(ColorMix::fit(tFish, tFish.mColors, tRack, tManual) == tManual, "protect manual blends");

   Comparison tReset(nullptr);
   const QJsonArray tOpening = ColorMix::fit(tFish, tFish.mColors, tRack, tFish.mMixes);
   const Mapping tDefault = Comparison::initialMapping(tFish, tFish.mColors, tRack, tOpening);
   tReset.initializeMixes(tOpening);
   tReset.setColors(tFish.mColors, tRack, tDefault);
   check(tDefault.value(1) == 1 && tDefault.value(6) == 9 && tDefault.value(9) == 12, "opening tool IDs");
   // Check reset behavior through the same history stack used by interactive edits.
   tReset.autoMatch(tFish, tFish.mColors, ColorMix::Mode::Needed);
   tReset.changeColor(1, false, Qt::magenta);
   const int tBefore = tReset.history().index();
   tReset.resetAndMatch(tFish, ColorMix::Mode::All);
   check(tReset.mixes().size() == 9 && tReset.sourceColors() == tFish.mColors &&
             tReset.history().index() == tBefore + 1,
         "mode switch resets and matches in one step");
   tReset.history().undo();
   check(tReset.matchMode() == ColorMix::Mode::Needed && tReset.mapping() == tMap &&
             tReset.sourceColors().value(1) == QColor(Qt::magenta),
         "undo mode switch restores edits");
   tReset.history().redo();
   check(tReset.matchMode() == ColorMix::Mode::All && tReset.mixes().size() == 9, "redo mode switch");
   tReset.resetAndMatch(tFish, ColorMix::Mode::Physical);
   check(tReset.mixes().isEmpty() && tReset.mapping().size() == 9, "physical mode matches immediately");
   tReset.resetAndMatch(tFish, ColorMix::Mode::Needed);
   check(tReset.mixes() == tFitted && tReset.mapping() == tMap, "rebuild all needed blends");
   tReset.changeColor(1, false, Qt::magenta);
   check(tReset.resetMapping(tFish) && tReset.mixes() == tOpening && tReset.mapping() == tDefault &&
             tReset.sourceColors() == tFish.mColors && tReset.printerColors() == tRack,
         "reset fish plate");
   check(!tReset.resetMapping(tFish), "no redundant reset step");
   tReset.history().undo();
   check(tReset.mapping() == tMap && tReset.mixes() == tFitted && tReset.sourceColors().value(1) == QColor(Qt::magenta),
         "undo reset in one step");
   tReset.history().redo();
   tReset.autoMatch(tFish, tFish.mColors, ColorMix::Mode::Physical);
   check(tReset.mixes().isEmpty() && tReset.resetMapping(tFish) && tReset.mixes() == tOpening,
         "reset restores imported recipes after physical match");
   tReset.autoMatch(tFish, tFish.mColors, ColorMix::Mode::All);
   check(tReset.resetMapping(tFish) && tReset.mapping() == tDefault, "reset all virtual");
   tReset.setScene(Scene(), PartEdits{{41, 2}});
   tReset.setColors(tFish.mColors, tRack, tDefault);
   check(tReset.resetMapping(tFish) && tReset.edits().isEmpty(), "reset part assignment");
   tReset.history().undo();
   check(tReset.edits().value(41) == 2, "restore part assignment on undo");

   tReset.resetAndMatch(tFish, ColorMix::Mode::Physical);
   check(tReset.edits().isEmpty(), "mode change clears part overrides");
   tReset.history().undo();
   check(tReset.edits().value(41) == 2, "undo mode change restores overrides");
   Comparison tSingle(nullptr);
   tSingle.setColors(tFish.mColors, Palette{{1, Qt::black}}, tDefault);
   bool tRejected = false;
   try
   {
      tSingle.resetAndMatch(tFish, ColorMix::Mode::All);
   }
   catch (const std::exception &)
   {
      tRejected = true;
   }
   check(tRejected && tSingle.matchMode() == ColorMix::Mode::Needed && tSingle.history().count() == 0 &&
             tSingle.mapping() == tDefault,
         "failed switch is atomic");

   // No imported ColorMix metadata. Duplicate targets can share a new recipe.
   const Palette tPlain{{1, QColor("#FF8000")}, {2, QColor("#FF8000")}, {3, QColor("#010101")}};
   const ColorMix::Plan tNew = ColorMix::match(Project(), tPlain, tRack, {}, {}, ColorMix::Mode::Needed);
   check(tNew.mMixes.size() == 1 && tNew.mMap.value(1) == 9 && tNew.mMap.value(2) == 9 && tNew.mMap.value(3) == 1,
         "create and reuse a missing blend, keep near-black physical");
   // The bottle's blue label can use a solid spool. Its amber trim benefits from a pair.
   const Palette tLoaded{{1, Qt::black}, {2, QColor("#0433FF")}, {3, QColor("#FFFB00")},
                         {4, QColor("#FF2600")}, {5, QColor("#73FDFF")}, {6, QColor("#FADA3D")},
                         {7, QColor("#D1BA7F")}, {8, Qt::white}};
   const Palette tBottle{{1, QColor("#0b5188")}, {2, QColor("#ca9267")}, {3, Qt::white}};
   const ColorMix::Plan tSmooth = ColorMix::match(Project(), tBottle, tLoaded, {}, {}, ColorMix::Mode::Smooth);
   check(tSmooth.mMap.value(1) == 2 && tSmooth.mMap.value(3) == 8 && tSmooth.mMap.value(2) == 9 &&
             tSmooth.mMixes.size() == 1 &&
             tSmooth.mMixes.first().toObject().value("components").toArray().size() == 2,
         "Reduced banding should retain useful pairs and reject distracting stripes");
   const PartEdits tParts{{47, 13}, {48, 2}};
   const ColorMix::Plan tPinned = ColorMix::match(tFish, tFish.mColors, tRack, tFitted, tParts, ColorMix::Mode::All);
   check(tPinned.mEdits.value(48) == 2 && tPinned.mMixes.at(tPinned.mEdits.value(47) - 9) == tFitted.at(4),
         "part assignments follow recipes when virtual slots move");
   const ColorMix::Plan tClear =
       ColorMix::match(tFish, tFish.mColors, tRack, tFitted, tParts, ColorMix::Mode::Physical);
   check(tClear.mEdits.size() == 1 && tClear.mEdits.value(48) == 2, "clear only virtual part overrides");
   const ColorMix::Plan tOne =
       ColorMix::match(Project(), tPlain, Palette{{1, Qt::red}}, {}, {}, ColorMix::Mode::Needed);
   check(tOne.mMixes.isEmpty() && tOne.mMap.value(1) == 1, "one-spool fallback");
}

//------------------------------------------------------------------------------
/**
 * @brief Reusing labels must preserve disjoint regions, volume boundaries and tool changes, even when
 *    another scene has the same number of faces.
 *
 * @details Shared vertices alone must not join distinct painted parts.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPartIndex()
{
   const QVector3D tA(0, 0, 0), tB(1, 0, 0), tC(0, 1, 0), tD(1, 1, 0), tE(2, 1, 0);
   Scene tScene;
   tScene.mFaces = {Face{tA, tB, tC, 1, 1, 1}, Face{tB, tC, tD, 1, 2, 1}, Face{tD, tE, QVector3D(2, 2, 0), 1, 3, 1},
                    Face{tA, tB, tC, 2, 4, 1}, Face{tA, tB, tC, 1, 5, 5}};
   PartIndex tIndex;
   const QBitArray tPair = tIndex.select(tScene, 0);
   check(tPair.count(true) == 2 && tIndex.select(tScene, 1) == tPair, "shared edge");
   for (int tI : {2, 3, 4})
   {
      const QBitArray tSingle = tIndex.select(tScene, tI);
      check(tSingle.count(true) == 1 && tSingle.testBit(tI), "isolated region");
   }
   Scene tNext = tScene;
   tNext.mFaces[4].mVolume = 1;
   check(tIndex.select(tNext, 4).count(true) == 3, "stale component labels");
   tNext.mFaces[0].mLeaf = 5;
   check(tIndex.select(tNext, 4).isEmpty(), "shared paint leaf");
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise the subdivision ordering, nested transforms and inherited tool.
 *
 * @details The visible region and the selected tool must agree on the same triangle.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPaint()
{
   QByteArray tMesh =
       R"(<model xmlns:slic3rpe="urn:prusa"><resources><object id="1"><mesh><vertices>
 <vertex x="0" y="0" z="0"/><vertex x="2" y="0" z="0"/><vertex x="0" y="2" z="0"/>
 </vertices><triangles><triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="841"/>
 <triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="045C2"/>
 <triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="480C5C3"/>
 </triangles></mesh></object>
 <object id="2"><components><component objectid="1" transform="1 0 0 0 1 0 0 0 1 3 0 0"/></components></object>
 </resources><build><item objectid="2" transform="1 0 0 0 1 0 0 0 1 0 4 0"/><item objectid="1"/></build></model>)";
   Scene tScene;
   tScene.read(tMesh, "<config><object id='1'><metadata key='extruder' value='6'/></object></config>");
   check(tScene.mFaces.size() == 18, "subdivision count");
   check(tScene.connectedPart(0).isEmpty(), "linked copies must not be edited together");
   const int tIds[] = {1, 2, 8, 1, 6, 8, 3, 2, 1};
   for (int tI = 0; tI < 18; ++tI)
   {
      check(tScene.mFaces[tI].mTool == tIds[tI % 9], "child color");
   }
   check(tScene.mFaces[0].mA == QVector3D(4, 5, 0) && tScene.mFaces[1].mA == QVector3D(3, 4, 0),
         "split orientation and transforms");
   tMesh.replace("v3=\"2\"", "v3=\"20\"");
   tScene.read(tMesh, QByteArray());
   check(tScene.mFaces.isEmpty() && !tScene.mWarning.isEmpty(), "faulty mesh warning");
}

//------------------------------------------------------------------------------
/**
 * @brief Capture one side of the comparison.
 *
 * @details Capture only the requested viewport to avoid unrelated changes in the other pane.
 *
 * @param aWidget Comparison under test.
 * @param aPane Preview side.
 *
 * @return Rendered pixels.
 */
//------------------------------------------------------------------------------
QImage pane(Comparison &aWidget, int aPane)
{
   QImage tImage = aWidget.grab().toImage();
   if (gpuRequired() && !aWidget.usingGpu())
   {
      throw std::runtime_error("GPU required but renderer used CPU");
   }
   int tW = (aWidget.width() - 8) / 2;
   return tImage.copy(aPane * (tW + 8), 36, tW, aWidget.height() - 40);
}

//------------------------------------------------------------------------------
/**
 * @brief Supply both positions so synthetic events are independent of the real cursor.
 *
 * @details Keep local and global positions consistent for synthesized mouse events.
 *
 * @param aView Comparison widget receiving the event.
 * @param aType Qt mouse event type.
 * @param aPoint Position in widget coordinates.
 * @param aButton Button that triggered the event.
 * @param aButtons Buttons held during the event.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void sendMouse(Comparison &aView, QEvent::Type aType, QPoint aPoint, Qt::MouseButton aButton, Qt::MouseButtons aButtons)
{
   const QPointF tGlobal = aView.mapToGlobal(aPoint);
   QMouseEvent tEvent(aType, QPointF(aPoint), tGlobal, aButton, aButtons, Qt::NoModifier);
   QApplication::sendEvent(&aView, &tEvent);
}

//------------------------------------------------------------------------------
/**
 * @brief Simulate a user click.
 *
 * @details Deliver a complete press and release sequence through Qt.
 *
 * @param aView Comparison under test.
 * @param aPoint Position in widget pixels.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void click(Comparison &aView, QPoint aPoint)
{
   sendMouse(aView, QEvent::MouseButtonPress, aPoint, Qt::LeftButton, Qt::LeftButton);
   sendMouse(aView, QEvent::MouseButtonRelease, aPoint, Qt::LeftButton, Qt::NoButton);
}

//------------------------------------------------------------------------------
/**
 * @brief Check physical ratios, zoom filtering and gradients at known heights.
 *
 * @details Known world heights provide a direct check of the spool selected for a layer.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkLayerSamples()
{
   LayerPreview tPreview;
   tPreview.configure(LayerPreview::Physical, 10.0, 2);
   check(tPreview.height() == 10.0, "Renderer clamped the exaggerated preview");
   LayerCamera tCamera;
   tCamera.mRight = QVector3D(1, 0, 0);
   tCamera.mEye = QVector3D(0, -1, 0);
   tCamera.mUp = QVector3D(0, 0, 1);
   tCamera.mExtent = QVector3D(5, 0, 5);
   tCamera.mCenter = QVector3D(0, 0, 5);
   tCamera.mScale = 10;
   tCamera.mY = 50;
   // A vertical wall provides a predictable model height at every sampled row.
   const Face tWall{{-5, 0, 0}, {5, 0, 0}, {5, 0, 10}, 1, 1, 1};
   QVector<QRgb> tLut(5 * 256);
   for (int tI = 0; tI < 256; ++tI)
   {
      tLut[256 + tI] = qRgb(tI, 0, 0);
      tLut[512 + tI] = qRgb(0, 0, tI);
      tLut[768 + tI] = qRgb(0, tI, 0);
      tLut[1024 + tI] = qRgb(tI / 2, 0, tI / 2);
   }
   const QRgb *tData = tLut.constData();
   const QJsonArray tParts{QJsonObject{{"extruder", 1}, {"ratio", 50}}, QJsonObject{{"extruder", 2}, {"ratio", 40}},
                           QJsonObject{{"extruder", 3}, {"ratio", 10}}};
   const QJsonArray tMixes{QJsonObject{{"kind", "fullspectrum"}, {"components", tParts}}};
   tPreview.configure(LayerPreview::Physical, .1, 2);
   tPreview.prepare(tCamera, 3, tMixes, {});
   QMap<QRgb, int> tCounts;
   for (int tY = 90; tY < 100; ++tY)
   {
      ++tCounts[tPreview.sample(tWall, 1, 5, tY, 4, 255, tData)];
   }
   check(tCounts[qRgb(255, 0, 0)] == 5 && tCounts[qRgb(0, 0, 255)] == 4 && tCounts[qRgb(0, 255, 0)] == 1,
         "Physical spool ratios");
   // A sloped face has changing height along a single screen row when
   // looking down on it. Screen-space stripes would fail this check.
   // At two layers per pixel the first red and blue bands share one sample.
   tCamera.mScale = 5;
   tPreview.prepare(tCamera, 3, tMixes, {});
   const QRgb tCovered = tPreview.sample(tWall, 1, 5, 74, 4, 255, tData);
   check(qAbs(qRed(tCovered) - 128) <= 1 && qAbs(qBlue(tCovered) - 128) <= 1,
         "Physical view undersampled adjacent layers");
   tCamera.mScale = 10;
   LayerCamera tTop = tCamera;
   tTop.mUp = QVector3D(0, 1, 0);
   tTop.mEye = QVector3D(0, 0, 1);
   const Face tSlope{{0, 0, 0}, {5, 0, 5}, {5, 5, 5}, 1, 1, 1};
   tPreview.prepare(tTop, 3, tMixes, {});
   check(tPreview.sample(tSlope, 2, 0, 49, 4, 255, tData) == qRgb(255, 0, 0) &&
             tPreview.sample(tSlope, 2, 1, 49, 4, 255, tData) == qRgb(0, 0, 255), "Tilted surface bands");
   const Face tCap{{0, 0, 1}, {5, 0, 1}, {5, 5, 1}, 1, 1, 1};
   check(tPreview.sample(tCap, 3, 2, 49, 4, 255, tData) == tPreview.sample(tCap, 3, 20, 47, 4, 255, tData),
         "Horizontal cap should use one spool");
   // Moving the camera should not change the filament at a fixed point on the model.
   tCamera.mY += 14;
   tPreview.prepare(tCamera, 3, tMixes, {});
   check(tPreview.sample(tWall, 1, 5, 113, 4, 255, tData) == qRgb(255, 0, 0), "Pan moved the layer origin");
   tPreview.configure(LayerPreview::Realistic, .1, 2);
   tCamera.mScale = 1;
   tPreview.prepare(tCamera, 3, tMixes, {});
   check(tPreview.sample(tWall, 1, 5, 68, 4, 255, tData) == tData[1279], "Distant wall should approach blend");
   tCamera.mScale = 50;
   tPreview.prepare(tCamera, 3, tMixes, {{1, 1.15}});
   const QRgb tOpaque = tPreview.sample(tWall, 1, 5, 311, 4, 255, tData);
   tPreview.prepare(tCamera, 3, tMixes, {{1, .85}});
   const QRgb tClear = tPreview.sample(tWall, 1, 5, 311, 4, 255, tData);
   check(qRed(tOpaque) > qRed(tClear) && qRed(tClear) > qRed(tData[1279]), "Optical contrast and zoom");
   const QJsonArray tStops{QJsonObject{{"extruder", 1}, {"position", 0}},
                           QJsonObject{{"extruder", 2}, {"position", 1}}};
   const QJsonObject tGradient{{"kind", "gradient"}, {"minz", 3}, {"maxz", 7}, {"components", tStops}};
   tPreview.configure(LayerPreview::Physical, .2, 2);
   tPreview.prepare(tCamera, 3, {tGradient}, {});
   check(tPreview.sample(tWall, 1, 5, 300, 4, 255, tData) == qRgb(255, 0, 0), "Gradient low stop");
   check(tPreview.sample(tWall, 1, 5, -175, 4, 255, tData) == qRgb(0, 0, 255), "Gradient high stop");
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise the shared mapped pass with the active CPU or GPU renderer.
 *
 * @details A render mode change should affect the mapped side independently of the original image.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkLayerPanes()
{
   Comparison tView(nullptr);
   tView.resize(808, 360);
   Scene tScene;
   tScene.mFaces.append(Face{{-5, 0, 0}, {5, 0, 0}, {5, 0, 10}, 1, 1, 1});
   tScene.mFaces.append(Face{{-5, 0, 0}, {5, 0, 10}, {-5, 0, 10}, 1, 2, 1});
   const QJsonArray tParts{QJsonObject{{"extruder", 1}, {"ratio", 1}}, QJsonObject{{"extruder", 2}, {"ratio", 1}}};
   tView.setScene(tScene);
   tView.initializeMixes({QJsonObject{{"kind", "fullspectrum"}, {"components", tParts}}});
   tView.setColors({{1, Qt::yellow}}, {{1, Qt::red}, {2, Qt::blue}}, {{1, 3}});
   const QImage tOriginal = pane(tView, 0);
   const QImage tBlend = pane(tView, 1);
   tView.setLayerPreview(LayerPreview::Physical, .15, 2);
   const QImage tBands = pane(tView, 1);
   check(tBands != tBlend && pane(tView, 0) == tOriginal, "Physical layers changed wrong pane");
   // A flat panel can avoid transverse stripes by stacking along its normal.
   int tChoice = -1;
   int tRuns = 0;
   QObject::connect(&tView, &Comparison::appearanceAxisChanged, &tView, [&](int aAxis) {
      tChoice = aAxis;
      ++tRuns;
   });
   tView.setLayerPreview(LayerPreview::Physical, 1., Comparison::BestAppearance);
   const QImage tAuto = pane(tView, 1);
   check(tChoice == 1 && tRuns == 1, "Automatic preview missed the unstriped axis");
   tView.resetView();
   check(pane(tView, 1) == tAuto && tRuns == 1, "Camera change rescored the mesh");
   tView.setLayerPreview(LayerPreview::Physical, 1., 1);
   check(pane(tView, 1) == tAuto, "Automatic and manual choices disagree");
   tView.setLayerPreview(LayerPreview::Physical, 1., Comparison::BestAppearance);
   tView.setColors({{1, Qt::yellow}}, {{1, Qt::red}, {2, Qt::blue}}, {{1, 1}});
   pane(tView, 1);
   check(tChoice == 2, "Identical candidates must prefer printer Z");
   tView.setColors({{1, Qt::yellow}}, {{1, Qt::red}, {2, Qt::blue}}, {{1, 3}});
   check(pane(tView, 1) == tAuto && tChoice == 1, "Reassignment did not refresh automatic axis");
   tView.setLayerPreview(LayerPreview::Physical, .30, 2);
   check(pane(tView, 1) != tBands, "Layer height did not update");
   tView.setLayerPreview(LayerPreview::Realistic, .15, 2);
   const QImage tReal = pane(tView, 1);
   check(tReal != tBands && tReal != tBlend && pane(tView, 0) == tOriginal, "Realistic surface");
   click(tView, QPoint(608, 180));
   check(tView.selectedTool() == 3 && tView.printerSelection(), "Bands must pick their virtual tool");
   tView.selectTool(0, false);
   tView.setLayerPreview(LayerPreview::Blended, .15, 2);
   check(pane(tView, 1) == tBlend && tView.history().count() == 0, "Preview mutated mapping or history");
}

//------------------------------------------------------------------------------
/**
 * @brief Locate the centers of the blue and yellow sample bars from their rendered pixels.
 *
 * @details A point inside the colored region is less sensitive to edge antialiasing.
 *
 * @param aImage Rendered test image.
 * @param aBlue True to locate the blue reference region.
 *
 * @return Widget point inside the requested reference bar.
 */
//------------------------------------------------------------------------------
QPoint barCenter(const QImage &aImage, bool aBlue)
{
   QRect tBounds;
   for (int tY = 0; tY < aImage.height(); ++tY)
   {
      for (int tX = 0; tX < aImage.width(); ++tX)
      {
         QColor tC = aImage.pixelColor(tX, tY);
         if (aBlue ? (tC.red() < 10 && tC.blue() > 125) : (tC.red() > 170 && tC.green() > 140 && tC.blue() < 40))
         {
            tBounds |= QRect(tX, tY, 1, 1);
         }
      }
   }
   check(!tBounds.isEmpty(), "sample bar not visible");
   return tBounds.center();
}

//------------------------------------------------------------------------------
/**
 * @brief The two bars can be edited independently even when a reset is undone.
 *
 * @details A local change and a whole-source change must remain independently reversible.
 *
 * @param aProject Project supplying the original settings and selected target.
 * @param aRack Physical palette for the test printer.
 * @param aMap Initial tool assignments.
 * @param aOutput Temporary destination for the mapped project.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPartHistory(const Project &aProject, const Palette &aRack, Mapping aMap, const QString &aOutput)
{
   Comparison tView(nullptr);
   tView.resize(808, 320);
   tView.setScene(aProject.mScene);
   tView.setColors(aProject.mColors, aRack, aMap);
   tView.setPartMode(true);
   QUndoStack &tHistory = tView.history();
   QImage tOriginal = pane(tView, 0);
   const QPoint tBlue = barCenter(tOriginal, true) + QPoint(0, 36);
   const QPoint tYellow = barCenter(tOriginal, false) + QPoint(0, 36);
   click(tView, tBlue);
   tView.assignPart(6);
   tView.assignPart(6);
   check(tHistory.count() == 1, "duplicate assignment added a step");
   tView.selectTool(0, false);
   QImage tFirst = pane(tView, 1);
   click(tView, tYellow);
   tView.assignPart(7);
   tView.selectTool(0, false);
   QImage tBoth = pane(tView, 1);
   check(tHistory.count() == 2 && tFirst != tBoth, "missing second edit");
   tHistory.undo();
   check(pane(tView, 1) == tFirst && tView.destination(0) == 6 && tView.destination(12) == 2,
         "undo affected other part");
   aProject.save(aOutput, aMap, aRack, tView.edits());
   Project tSaved = Project::load(aOutput);
   check(tSaved.mScene.mFaces.at(0).mTool == 6 && tSaved.mScene.mFaces.at(12).mTool == 2,
         "saved file does not reflect undo");
   tHistory.redo();
   check(pane(tView, 1) == tBoth, "redo did not restore preview");
   // Clearing local assignments must itself be reversible.
   tView.clearParts();
   check(tView.edits().isEmpty(), "reset edits");
   tHistory.undo();
   check(pane(tView, 1) == tBoth, "undo reset");
   tHistory.redo();
   check(tView.edits().isEmpty(), "redo reset");
   tHistory.undo();
   click(tView, tYellow);
   tView.assignPart(7);
   check(tHistory.canRedo(), "no-op lost redo history");
   tView.assignPart(8);
   check(!tHistory.canRedo(), "new edit retained redo history");
   tHistory.undo();
   check(tView.partTarget() == 7, "restore previous override");
   aMap[2] = 4;
   tView.setColors(aProject.mColors, aRack, aMap);
   tHistory.undo();
   check(tView.partTarget() == 4, "undo should use current source default");
   tView.setScene(aProject.mScene);
   check(!tHistory.canUndo() && !tHistory.canRedo() && tView.edits().isEmpty(), "new scene retained history");
}

//------------------------------------------------------------------------------
/**
 * @brief Color history must be independent of mapping snapshots, even when an unassigned source color
 *    is corrected or the spool rack changes.
 *
 * @details Compare both swatches and rendered pixels before and after undo.
 *
 * @param aProject Project supplying the original settings and selected target.
 * @param aRack Physical palette for the test printer.
 * @param aMap Initial tool assignments.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkColorHistory(const Project &aProject, Palette aRack, Mapping aMap)
{
   Comparison tView(nullptr);
   tView.resize(808, 320);
   tView.setScene(aProject.mScene);
   tView.setColors(aProject.mColors, aRack, aMap);
   QUndoStack &tHistory = tView.history();
   // Capture both panes to detect a color edit leaking into the opposite preview.
   const QImage tOriginal = pane(tView, 0);
   const QImage tPrinter = pane(tView, 1);
   tView.changeColor(1, false, QColor("#B01D4A"));
   const QImage tChanged = pane(tView, 0);
   check(tOriginal != tChanged && pane(tView, 1) == tPrinter, "source swatch changed printer");
   tView.changeColor(1, true, QColor("#23AC68"));
   const QImage tSpool = pane(tView, 1);
   check(tSpool != tPrinter && pane(tView, 0) == tChanged, "printer swatch changed source");
   // Treat a complete mapping swap as one command after the two color edits.
   Mapping tNext = aMap;
   tNext[1] = 2;
   tNext[2] = 1;
   tView.changeMapping(tNext, "Auto-match colors");
   check(tHistory.count() == 3, "expected two colors and one map");
   tHistory.undo();
   check(tView.mapping() == aMap && pane(tView, 1) == tSpool, "mapping undo changed spool");
   tHistory.undo();
   check(pane(tView, 1) == tPrinter && pane(tView, 0) == tChanged, "printer undo");
   // No-op edits must leave the redo branch intact.
   tView.changeColor(1, true, aRack.value(1));
   tView.changeColor(1, false, QColor());
   check(tHistory.count() == 3 && tHistory.canRedo(), "unchanged or canceled color discarded redo");
   tHistory.undo();
   check(pane(tView, 0) == tOriginal, "source undo");
   tHistory.redo();
   tHistory.redo();
   check(pane(tView, 0) == tChanged && pane(tView, 1) == tSpool, "color redo");
   tHistory.redo();
   check(tView.mapping() == tNext, "redo after color changes");
   tHistory.undo();
   tView.changeColor(1, false, QColor("#FFEEDD"));
   check(!tHistory.canRedo(), "new color failed to branch history");
   // An unknown author color must survive undo as distinct from an explicit black.
   Palette tUnknown = aProject.mColors;
   tUnknown[1] = QColor();
   tView.setScene(aProject.mScene);
   tView.setColors(tUnknown, aRack, aMap);
   QImage tGray = pane(tView, 0);
   tView.changeColor(1, false, QColor(Qt::black));
   check(pane(tView, 0) != tGray, "unknown color treated as black");
   tHistory.undo();
   check(pane(tView, 0) == tGray, "unknown color not restored");

   // Restoring several author colors should take a single undo step.
   const Palette tPartial{{1, QColor("#566677")}, {2, QColor("#E63004")}, {3, QColor()}, {150, QColor(Qt::red)}};
   const int tBefore = tHistory.index();
   check(tView.restoreAuthorColors(tPartial) == 2 && tHistory.index() == tBefore + 1,
         "restore known source colors in one step");
   Palette tExpected = tUnknown;
   tExpected[1] = tPartial.value(1);
   tExpected[2] = tPartial.value(2);
   check(tView.sourceColors() == tExpected && tView.mapping() == aMap && tView.printerColors() == aRack &&
             pane(tView, 1) == tPrinter,
         "restore changed destinations");
   tHistory.undo();
   check(tView.sourceColors() == tUnknown && pane(tView, 0) == tGray, "undo author colors");
   check(!tView.restoreAuthorColors(tUnknown) && tHistory.canRedo(), "no-op lost redo");
   tHistory.redo();
   check(tView.sourceColors() == tExpected, "redo author colors");
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise mixed actions, including a manual merge and one batch match.
 *
 * @details Interleave batch matching and manual assignments to test command order.
 *
 * @param aProject Project supplying the original settings and selected target.
 * @param aRack Physical palette for the test printer.
 * @param aMap Initial tool assignments.
 * @param aOutput Temporary destination for the mapped project.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkMappingHistory(const Project &aProject, const Palette &aRack, Mapping aMap, const QString &aOutput)
{
   Comparison tView(nullptr);
   tView.resize(808, 320);
   tView.setScene(aProject.mScene);
   tView.setColors(aProject.mColors, aRack, aMap);
   QUndoStack &tHistory = tView.history();
   tView.setPartMode(true);
   click(tView, barCenter(pane(tView, 0), true) + QPoint(0, 36));
   tView.assignPart(6);
   tView.selectTool(0, false);
   // Interleave a manual mapping with automatic matching to check undo order.
   Mapping tManual = aMap;
   tManual[2] = 3;
   tView.changeMapping(tManual, "dropdown");
   Mapping tWhole = tManual;
   tWhole[1] = 8;
   tView.changeMapping(tWhole, "whole tool");
   QImage tBefore = pane(tView, 1);
   Palette tReverse;
   for (int tI = 1; tI <= 8; ++tI)
   {
      tReverse[tI] = aRack.value(9 - tI);
   }
   Mapping tMatch = Project::match(aProject.mColors, tReverse);
   tView.changeMapping(tMatch, "Auto-match colors");
   check(tHistory.count() == 4 && tView.mapping() == tMatch && tView.destination(0) == 6,
         "batch match must retain part edits");
   tHistory.undo();
   check(tView.mapping() == tWhole && pane(tView, 1) == tBefore, "undo all matched rows");
   tView.changeMapping(tWhole, "unchanged");
   check(tHistory.canRedo(), "no-op discarded match");
   tView.setColors(aProject.mColors, tReverse, tView.mapping());
   tHistory.redo();
   check(tView.mapping() == tMatch, "redo match snapshot");
   tHistory.undo();
   tHistory.undo();
   check(tView.mapping() == tManual && tView.destination(0) == 6, "undo whole assignment");
   aProject.save(aOutput, tView.mapping(), tReverse, tView.edits());
   Project tSaved = Project::load(aOutput);
   check(tSaved.mScene.mFaces.at(0).mTool == 6 && tSaved.mScene.mFaces.at(12).mTool == 3,
         "save must use restored defaults plus overrides");
   tHistory.undo();
   check(tView.mapping() == aMap && tView.destination(0) == 6, "undo dropdown");
   tHistory.undo();
   check(tView.edits().isEmpty() && !tHistory.canUndo(), "undo part after mapping edits");
   tHistory.redo();
   tView.changeMapping(tWhole, "new edit");
   check(!tHistory.canRedo() && tHistory.count() == 2, "discard previous branch");
   tView.setScene(aProject.mScene);
   check(tHistory.count() == 0, "history leaked across projects");
}

//------------------------------------------------------------------------------
/**
 * @brief High and non-contiguous source IDs must render and pick independently of rack IDs.
 *
 * @details Use sparse source identifiers to expose assumptions about the target rack size.
 *
 * @param aScene Expanded scene in world coordinates.
 * @param aRack Physical palette for the test printer.
 * @param aMap Initial tool assignments.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkHighSources(Scene aScene, const Palette &aRack, Mapping aMap)
{
   Palette tColors = aRack;
   for (Face &tF : aScene.mFaces)
   {
      if (tF.mTool == 1)
      {
         tF.mTool = 150;
      }
   }
   tColors[150] = tColors.take(1);
   aMap.remove(1);
   aMap[150] = 1;
   Comparison tView(nullptr);
   tView.resize(808, 320);
   tView.setScene(aScene);
   tView.setColors(tColors, aRack, aMap);
   const QImage tOriginal = pane(tView, 0);
   check(tOriginal == pane(tView, 1), "sparse source palette");
   QPoint tBlue = barCenter(tOriginal, true) + QPoint(0, 36);
   click(tView, tBlue);
   check(tView.selectedTool() == 150, "high source pick");
   tView.selectTool(0, false);
   aMap[150] = 4;
   tView.changeMapping(aMap, "sparse source");
   check(pane(tView, 1) != tOriginal, "high source remap");
   tView.history().undo();
   check(pane(tView, 1) == tOriginal, "high source undo");
   tView.setPartMode(true);
   click(tView, tBlue);
   tView.assignPart(8);
   check(tView.partTarget() == 8, "high source part override");
}

//------------------------------------------------------------------------------
/**
 * @brief Verify highlighting against the original preview.
 *
 * @details Cross-check the selected face against the linked controls.
 *
 * @param aView Comparison under test.
 * @param aOriginal Unhighlighted image.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkSelection(Comparison &aView, const QImage &aOriginal)
{
   QPoint tOne = barCenter(aOriginal, true);
   QPoint tTwo = barCenter(aOriginal, false);
   QPoint tOffset(0, 36);
   QPoint tMapped((aView.width() + 8) / 2, 36);
   QImage tBefore = pane(aView, 1);
   click(aView, tOne + tOffset);
   check(aView.selectedTool() == 1 && !aView.printerSelection(), "source pick");
   check(pane(aView, 0).pixel(tOne) == aOriginal.pixel(tOne) && pane(aView, 0).pixel(tTwo) != aOriginal.pixel(tTwo) &&
             pane(aView, 1).pixel(tTwo) != tBefore.pixel(tTwo),
         "source isolation");
   click(aView, tOne + tMapped);
   check(aView.selectedTool() == 2 && aView.printerSelection(), "printer pick");
   check(pane(aView, 0).pixel(tOne) == aOriginal.pixel(tOne) && pane(aView, 0).pixel(tTwo) == aOriginal.pixel(tTwo) &&
             pane(aView, 1).pixel(tTwo) == tBefore.pixel(tTwo) && pane(aView, 1) != tBefore,
         "merged tool highlighting");
   click(aView, QPoint(8, 46));
   check(!aView.selectedTool() && pane(aView, 0) == aOriginal && pane(aView, 1) == tBefore, "clear on background");
   aView.selectTool(3, false);
   sendMouse(aView, QEvent::MouseButtonPress, QPoint(20, 80), Qt::LeftButton, Qt::LeftButton);
   sendMouse(aView, QEvent::MouseMove, QPoint(85, 100), Qt::NoButton, Qt::LeftButton);
   sendMouse(aView, QEvent::MouseButtonRelease, QPoint(85, 100), Qt::LeftButton, Qt::NoButton);
   check(aView.selectedTool() == 3, "drag changed selection");
   aView.selectTool(0, false);
   // Pick before the settle timer fires. The image and ID scales must agree.
   click(aView, barCenter(pane(aView, 0), true) + tOffset);
   check(aView.selectedTool() == 1, "full-detail picking after drag");
   aView.selectTool(0, false);
   aView.resetView();
}

//------------------------------------------------------------------------------
/**
 * @brief Verify cooperative cancellation and a fresh, complete retry.
 *
 * @details Record the last progress update and optionally interrupt loading. The test can
 *    distinguish deliberate cancellation from a parser failure.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Probe : public LoadProgress
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Cancellation marker that distinguishes a user request from a failed operation.
    *
    * @details Catch this marker separately from parse and I/O errors so expected interruption is not
    *    reported as corruption.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Canceled
   {
   };
   int mLast = -1;
   bool mCancel = true;

   //------------------------------------------------------------------------------
   /**
    * @brief Validate monotonic progress and simulate cancellation on request.
    *
    * @details Interrupt work at a progress checkpoint to exercise the cancellation path.
    *
    * @param aPercent Progress percentage.
    * @param aStage Human-readable operation stage.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void report(int aPercent, const QString &aStage) override
   {
      if (aPercent < mLast || aPercent > 100 || aStage.isEmpty())
      {
         throw std::logic_error("Invalid progress update");
      }
      mLast = aPercent;
      if (mCancel && aPercent >= 25)
      {
         throw Canceled();
      }
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Rocket has one volume.
 *
 * @details Its red nose and three separate fins share source 3. Check both the live image and the
 *    actual paint stream after a save. Use the painted rocket to check that local overrides survive
 *    export and reopening.
 *
 * @param aPath Input path for this case.
 * @param aRack Physical palette for the test printer.
 * @param aOutput Temporary destination for the mapped project.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPartMapping(const QString &aPath, const Palette &aRack, const QString &aOutput)
{
   // Interrupt the first load and retry with cancellation disabled.
   Probe tProbe;
   bool tCanceled = false;
   try
   {
      Project::load(aPath, &tProbe);
   }
   catch (const Probe::Canceled &)
   {
      tCanceled = true;
   }
   check(tCanceled, "load cancellation");
   tProbe.mLast = -1;
   tProbe.mCancel = false;
   Project tProject = Project::load(aPath, &tProbe);
   check(tProbe.mLast >= 98, "preview prepared");
   Mapping tMap = {{1, 1}, {2, 2}, {3, 3}, {4, 4}};
   Comparison tView(nullptr);
   tView.resize(808, 320);
   tView.setScene(tProject.mScene);
   tView.setColors(tProject.mColors, aRack, tMap);
   tView.setPartMode(true);
   QImage tOriginal = pane(tView, 0);
   // Locate the nose in the rendered image so the test follows the actual camera.
   QPoint tHit;
   for (int tY = 0; tY < tOriginal.height() && tHit.isNull(); ++tY)
   {
      for (int tX = 0; tX < tOriginal.width(); ++tX)
      {
         QColor tC = tOriginal.pixelColor(tX, tY);
         if (tC.red() > 136 && tC.green() < 65)
         {
            tHit = QPoint(tX, tY + 40);
            break;
         }
      }
   }
   check(!tHit.isNull(), "nose not visible");
   click(tView, tHit);
   check(tView.hasPart() && tView.selectedTool() == 3, "nose pick");
   tView.assignPart(6);
   check(tView.edits().size() == 960 && tView.partTarget() == 6, "wrong region size");
   tView.selectTool(0, false);
   check(tOriginal == pane(tView, 0), "local edit changed original");
   // Reload the archive to check that fins sharing the nose tool kept their assignments.
   tProject.save(aOutput, tMap, aRack, tView.edits());
   Project tSaved = Project::load(aOutput);
   int tNose = 0, tFins = 0;
   for (int tI = 0; tI < tProject.mScene.mFaces.size(); ++tI)
   {
      const Face &tF = tProject.mScene.mFaces.at(tI);
      int tActual = tSaved.mScene.mFaces.at(tI).mTool;
      if (tF.mTool == 3 && tF.mA.z() >= 60)
      {
         ++tNose;
         check(tActual == 6, "nose was not saved");
      }
      else
      {
         if (tF.mTool == 3)
         {
            ++tFins;
         }
         check(tActual == tF.mTool, "unrelated surface changed");
      }
   }
   check(tNose == 960 && tFins == 72, "fixture changed");
   Comparison tReload(nullptr);
   tReload.resize(tView.size());
   tReload.setScene(tSaved.mScene);
   tReload.setColors(tSaved.mColors, aRack, tMap);
   check(pane(tView, 1) == pane(tReload, 0), "part preview differs after reopen");
   click(tView, tHit + QPoint(408, 0));
   check(tView.printerSelection() && tView.selectedTool() == 6, "mapped part pick");
   click(tView, tHit);
   tView.assignPart(3);
   check(tView.edits().isEmpty(), "release override");
   tView.assignPart(7);
   Palette tSmall = {{1, Qt::red}, {2, Qt::blue}};
   Palette tSources = tProject.mColors;
   tSources[3] = Qt::green;
   tView.configure(tSources, tSmall);
   check(tView.edits().isEmpty() && tView.mapping().value(3) == 0 && tView.mapping().value(2) == 2,
         "removed tools must not remain assigned");
   tView.history().undo();
   check(tView.sourceColors() == tProject.mColors && tView.printerColors() == aRack && tView.mapping() == tMap &&
             tView.edits().values().contains(7),
         "undo tool count");
   tView.history().redo();
   check(tView.printerColors() == tSmall && tView.edits().isEmpty(), "redo tool count");
   tView.history().undo();
   tView.clearParts();
   check(tView.edits().isEmpty() && !tView.hasPart(), "reset overrides");
   Palette tLarge = aRack;
   for (int tI = 9; tI <= Project::MaxTools; ++tI)
   {
      tLarge[tI] = QColor::fromHsv((tI * 19) % 360, 190, 200);
   }
   tView.configure(tProject.mColors, tLarge);
   click(tView, tHit);
   tView.assignPart(36);
   tView.history().undo();
   check(tView.edits().isEmpty(), "undo T36");
   tView.history().redo();
   check(tView.partTarget() == 36, "high printer tool pick");
   tView.selectTool(0, false);
   tProject.save(aOutput, tMap, tLarge, tView.edits());
   Project tLargeSaved = Project::load(aOutput);
   check(tLargeSaved.mUsed.contains(36) && tLargeSaved.mColors.size() == Project::MaxTools, "tool 36 export");
   tReload.setScene(tLargeSaved.mScene);
   tReload.setColors(tLargeSaved.mColors, tLarge, tMap);
   check(pane(tView, 1) == pane(tReload, 0), "tool 36 part preview after reopen");

   const QJsonArray tMixes = QJsonDocument::fromJson(R"([{"kind":"fullspectrum","components":[
      {"extruder":1,"ratio":0.6},{"extruder":2,"ratio":0.4}]}])")
                                 .array();
   tView.changeMixes(tMixes);
   tView.history().undo();
   check(tView.mixes().isEmpty(), "undo virtual extruder");
   tView.history().redo();
   click(tView, tHit);
   tView.assignPart(37);
   check(tView.partTarget() == 37, "select virtual extruder");
   const int tHovered = tView.visibleFace(tHit + QPoint(408, 0), true);
   check(tHovered >= 0 && tView.destination(tHovered) == 37 && tView.partTarget() == 37,
         "hover respects the virtual part override without changing selection");
   tMap[2] = 37;
   tView.changeMapping(tMap, "virtual assignment");
   tView.configure(tProject.mColors, aRack);
   check(tView.mapping().value(2) == 9 && tView.edits().values().contains(9), "renumber virtual tool");
   tView.history().undo();
   tView.selectTool(0, false);
   tProject.save(aOutput, tView.mapping(), tLarge, tView.edits(), nullptr, tView.mixes());
   const Project tMixed = Project::load(aOutput);
   tReload.setScene(tMixed.mScene);
   tReload.setColors(tMixed.mColors, tLarge, tMap);
   check(tMixed.mUsed.contains(37) && pane(tView, 1) == pane(tReload, 0), "ColorMix preview after reopen");
}
} // namespace
} // namespace ColorMapper

//------------------------------------------------------------------------------
/**
 * @brief Run the fixture checks and report the first failure.
 *
 * @details Initialize the widget environment before dispatching the rendering checks.
 *
 * @param aArgumentCount Number of arguments.
 * @param aArguments Test program and fixture path.
 *
 * @return Zero on success.
 */
//------------------------------------------------------------------------------
int main(int aArgumentCount, char **aArguments)
{
   using namespace ColorMapper;
   QApplication tApp(aArgumentCount, aArguments);
   try
   {
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
      if (gpuRequired())
      {
         checkGpuDepth();
      }
#endif
      Project tImported;
      tImported.mPrinterId = "My custom printer";
      check(PrinterTarget::originalPreset(tImported).isEmpty(), "unknown printer fallback");
      tImported.mPrinterModel = "COREONE_INDX8T";
      tImported.mPrinterVariant = "HF0.4";
      const QString tPreset = PrinterTarget::originalPreset(tImported);
      check(tPreset == "Prusa CORE One INDX 8T HF0.4 nozzle", "match model and variant");
      PrinterButton tButton(nullptr);
      tButton.setPrinter(true, tImported.mPrinterId, tPreset, true);
      check(tButton.isEnabled() && tButton.accessibleName().contains(tImported.mPrinterId), "printer photo action");
      TargetPicker tUnknown(nullptr, tImported.mPrinterId, tPreset, true);
      check(tUnknown.selection().isEmpty(), "avoid guessing an unrecognized nozzle");
      tImported.mPrinterId = "Ultimaker S3";
      tImported.mPrinterModel.clear();
      TargetPicker tLate(nullptr, tImported.mPrinterId, PrinterTarget::originalPreset(tImported));
      tLate.show();
      tApp.processEvents();
      QListWidget *tList = tLate.findChild<QListWidget *>();
      check(tList && tList->currentItem() && tList->currentItem()->isSelected() &&
                tList->viewport()->rect().contains(tList->visualItemRect(tList->currentItem()).center()),
            "scroll to and highlight original printer");
      tLate.close();
      TargetPicker tPicker(nullptr, "Original printer", "Prusa CORE One INDX 8T HF0.4 nozzle");
      check(tPicker.selection() == "Prusa CORE One INDX 8T HF0.4 nozzle", "selected nozzle");
      QComboBox *tVariants = tPicker.findChild<QComboBox *>();
      check(tVariants && tVariants->count() == 4, "group INDX nozzle variants");
      tVariants->setCurrentIndex(0);
      check(tPicker.selection() == "Prusa CORE One INDX 8T 0.25 nozzle", "change nozzle");
      tPicker.findChild<QLineEdit *>()->setText("Snapmaker");
      check(tPicker.selection().isEmpty(), "hidden selection");
      tPicker.keep();
      check(tPicker.result() == QDialog::Accepted && tPicker.selection().isEmpty(), "keep source printer");
      checkPaint();
      checkPartIndex();
      checkFishBlends();
      checkLayerSamples();
      checkLayerPanes();
      Project tProject = Project::load(tApp.arguments().at(1));
      const QImage tThumbnail = Comparison::thumbnail(tProject.mScene, tProject.mColors);
      check(!tThumbnail.isNull() && Comparison::thumbnail(Scene(), Palette()).isNull(),
            "plate thumbnail requires visible geometry");
      bool tColored = false;
      for (int tY = 0; tY < tThumbnail.height() && !tColored; ++tY)
      {
         for (int tX = 0; tX < tThumbnail.width() && !tColored; ++tX)
         {
            tColored = tThumbnail.pixelColor(tX, tY).saturation() > 0;
         }
      }
      check(tColored, "plate thumbnail uses source colors");
      check(tProject.mScene.mFaces.size() == 96, "sample triangles");
      Palette tRack = tProject.mColors;
      Mapping tMap;
      for (int tI = 1; tI <= 8; ++tI)
      {
         tMap[tI] = tI;
      }
      Comparison tView(nullptr);
      tView.resize(808, 320);
      PaintCounter tFrames;
      QObject::connect(&tView, &Comparison::previewsPainted, &tFrames, &PaintCounter::record);
      tView.setScene(tProject.mScene);
      tView.setColors(tProject.mColors, tRack, tMap);
      // Keep temporary files scoped to this operation so failures also clean them up.
      QTemporaryDir tHistoryDir;
      // The first face must win equal depth ties across every render strip.
      Scene tOverlap;
      tOverlap.mFaces.append(Face{QVector3D(), QVector3D(1, 0, 0), QVector3D(0, 1, 0), 1, 1, 1});
      Comparison tStrips(nullptr);
      tStrips.resize(408, 200);
      tStrips.setScene(tOverlap);
      tStrips.setColors(tProject.mColors, tRack, tMap);
      const QImage tReference = pane(tStrips, 0);
      Face tBehind = tOverlap.mFaces.constFirst();
      tBehind.mTool = 2;
      for (int tI = 1; tI < 4096; ++tI)
      {
         tOverlap.mFaces.append(tBehind);
      }
      tStrips.setScene(tOverlap);
      tStrips.setColors(tProject.mColors, tRack, tMap);
      check(tReference == pane(tStrips, 0) && tReference == pane(tStrips, 1), "strip coverage");
      checkHighSources(tProject.mScene, tRack, tMap);
      checkColorHistory(tProject, tRack, tMap);
      checkMappingHistory(tProject, tRack, tMap, tHistoryDir.filePath("mixed.3mf"));
      checkPartHistory(tProject, tRack, tMap, tHistoryDir.filePath("undo.3mf"));
      check(tFrames.mCount == 0, "preview reported before painting");
      QImage tOriginal = pane(tView, 0);
      check(tFrames.mCount == 1, "missing first frame notification");
      check(tOriginal == pane(tView, 1), "identity views");
      tMap[1] = 2;
      tView.setColors(tProject.mColors, tRack, tMap);
      check(tOriginal == pane(tView, 0) && tOriginal != pane(tView, 1), "only target changes");
      checkSelection(tView, tOriginal);
      // Keep temporary files scoped to this operation so failures also clean them up.
      QTemporaryDir tDir;
      checkPartMapping(QFileInfo(tProject.mPath).dir().filePath("Rocket.3mf"), tRack, tDir.filePath("nose.3mf"));
      QString tOutput = tDir.filePath("mapped.3mf");
      tProject.save(tOutput, tMap, tRack);
      Project tMapped = Project::load(tOutput);
      check(tMapped.mScene.mFaces.size() == 96, "saved mesh");
      for (int tI = 0; tI < 96; ++tI)
      {
         int tId = tProject.mScene.mFaces.at(tI).mTool;
         check(tId == tI / 12 + 1 && tMapped.mScene.mFaces.at(tI).mTool == tMap[tId],
               "preview and saved assignments differ");
      }
      // Both bars now inherit tool 2. Add paint to the first volume only.
      Mapping tIdentity;
      for (int tI = 1; tI <= 8; ++tI)
      {
         tIdentity[tI] = tI;
      }
      QBitArray tBar = tMapped.mScene.connectedPart(0);
      check(tBar.count(true) == 12, "volume boundary");
      PartEdits tEdits;
      for (int tI = 0; tI < tBar.size(); ++tI)
      {
         if (tBar.testBit(tI))
         {
            tEdits[tMapped.mScene.mFaces.at(tI).mLeaf] = 8;
         }
      }
      QString tBars = tDir.filePath("local.3mf");
      tMapped.save(tBars, tIdentity, tRack, tEdits);
      Project tRepainted = Project::load(tBars);
      for (int tI = 0; tI < 96; ++tI)
      {
         check(tRepainted.mScene.mFaces.at(tI).mTool == (tI < 12 ? 8 : tMapped.mScene.mFaces.at(tI).mTool),
               "inherited assignment changed");
      }
      Comparison tReload(nullptr);
      tReload.resize(tView.size());
      tReload.setScene(tMapped.mScene);
      tReload.setColors(tMapped.mColors, tRack, tMap);
      check(pane(tView, 1) == pane(tReload, 0), "saved pixels differ");
      tMap[1] = 1;
      tView.setColors(tProject.mColors, tRack, tMap);
      sendMouse(tView, QEvent::MouseMove, QPoint(50, 20), Qt::NoButton, Qt::LeftButton);
      check(pane(tView, 0) != tOriginal && pane(tView, 0) == pane(tView, 1), "orbit synchronization");
      tView.resetView();
      check(pane(tView, 0) == tOriginal, "reset view");
      check(tFrames.mCount == 1, "redrawing a scene completed the load twice");
      Scene tUnavailable;
      tUnavailable.mWarning = "Preview unavailable";
      tView.setScene(tUnavailable);
      check(tFrames.mCount == 1, "warning reported before painting");
      tView.grab();
      check(tFrames.mCount == 2, "preview warning did not complete the load");
   }
   catch (const std::exception &tE)
   {
      std::cerr << tE.what() << std::endl;
      return 1;
   }
   return 0;
}

// UNCLASSIFIED

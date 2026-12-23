#include "ColorMix.h"
#include "Studio.h"
#include "MixDialog.h"
#include "Comparison.h"
#include "TargetPicker.h"
#include "PrinterButton.h"
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>

namespace
{
bool gpuRequired()
{
  return qEnvironmentVariableIntValue("INDX_REQUIRE_METAL") ||
         qEnvironmentVariableIntValue("INDX_REQUIRE_D3D11") ||
         qEnvironmentVariableIntValue("INDX_REQUIRE_OPENGL");
}

class PaintCounter : public QObject
{
public:
  int count = 0;
  void record() { ++count; }
};

void check(bool aOk, const char *aDescription)
{
  if (!aOk)
    throw std::runtime_error(aDescription);
}
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
/** Odd width exercises padded readback. The upper triangle is closer to
 * the eye. A vertically inverted image or incorrect depth test fails here. */
void checkGpuDepth()
{
  PreviewGpu tGpu;
  const QVector3D tRight(1, 0, 0), tUp(0, 1, 0), tEye(0, 0, 1);
  const QSize tSize(67, 41);
  QVector<quint32> tPixels(67 * 41);
  QVector<Face> tFaces;
  tFaces.append(Face{QVector3D(-1, -1, 0), QVector3D(1, -1, 0),
                     QVector3D(-1, 1, 0), 1, 1, 1});
  tFaces.append(Face{QVector3D(-1, 0, 1), QVector3D(0, 0, 1),
                     QVector3D(-1, 1, 1), 2, 2, 1});
  check(tGpu.draw(tFaces, tSize, QVector3D(), tRight, tUp, tEye, tEye, 16, 33, 20, 2,
                  tPixels.data()), "GPU initialization or drawing failed");
  check((tPixels.at(15 * 67 + 21) >> 8) == 2, "GPU front face");
  check((tPixels.at(26 * 67 + 21) >> 8) == 1, "GPU lower face");
  check(tPixels.at(20 * 67 + 60) == 0, "GPU background");

  // Exercise a second mesh upload beyond the 4096-face batch boundary.
  tGpu.clearMesh();
  const Face tBack = tFaces.at(0), tFront = tFaces.at(1);
  tFaces.fill(tBack, 4096);
  tFaces.append(tFront);
  tPixels.resize(73 * 43);
  check(tGpu.draw(tFaces, QSize(73, 43), QVector3D(), tRight, tUp, tEye, tEye, 16, 33, 20, 2,
                  tPixels.data()), "GPU resize or mesh replacement failed");
  check((tPixels.at(15 * 73 + 21) >> 8) == 4097, "GPU high face ID");
  check((tPixels.at(26 * 73 + 21) >> 8) == 1, "GPU depth tie");
}
#endif

/** Five original spools and four virtual shades from the fish regression. */
void checkFishBlends()
{
  Project tFish;
  tFish.colors = {{1,QColor("#FF8000")},{2,Qt::black},{3,Qt::white},
                  {4,QColor("#00FF00")},{5,QColor("#800000")}};
  const QStringList tSwatches{"#c94700","#9d2100","#009700","#1f4700"};
  const QStringList tLabels{"Red","Maroon","Green","Forest"};
  for (int i = 0; i < 4; ++i)
  {
    const double tRatio = i % 2 ? 0.5 : 0.75;
    const QJsonArray tParts{QJsonObject{{"extruder",i<2 ? 1 : 4},{"ratio",tRatio}},
                            QJsonObject{{"extruder",5},{"ratio",1-tRatio}}};
    QJsonObject tMix{{"id",6+i},{"color",tSwatches.at(i)},{"kind","fullspectrum"},
                     {"components",tParts}};
    tFish.colors[6+i] = QColor(tSwatches.at(i));
    check(ColorMix::preview(tMix,tFish.colors)==tFish.colors.value(6+i),"original blend prediction");
    tFish.mixes.append(tMix);
  }
  const Palette tRack{{1,Qt::black},{2,Qt::blue},{3,Qt::yellow},{4,Qt::red},
                      {5,Qt::cyan},{6,Qt::yellow},{7,QColor("#D9B88A")},{8,Qt::white}};
  Comparison tView(nullptr);
  tView.initializeMixes(tFish.mixes);
  tView.setColors(tFish.colors,tRack,Mapping());
  tView.autoMatch(tFish,tFish.colors,ColorMix::Mode::Needed);
  const QJsonArray tFitted = tView.mixes();
  const Mapping tMap = tView.mapping();
  check(tFitted.size()==7 && ColorMix::valid(tFitted,8),"four fitted blends");
  for (int i=0; i<4; ++i)
  {
    const QColor tMatch = ColorMix::preview(tFitted.at(i).toObject(),tRack);
    check(tMap.value(i+6)==i+9 && Studio::colorName(tMatch)==tLabels.at(i),
          "source virtual mapped to corresponding fitted recipe");
  }
  tView.autoMatch(tFish,tFish.colors,ColorMix::Mode::Needed);
  check(tView.history().count()==1,"repeat match is stable");
  tView.history().undo();
  check(tView.mixes()==tFish.mixes && tView.mapping().isEmpty(),"undo blend and map together");
  tView.history().redo();
  check(tView.mixes()==tFitted && tView.mapping()==tMap,"redo fitted blends");
  const QString tOrange = Studio::mixTip(tFitted.at(4).toObject(),tRack,5,13,
      ColorMix::preview(tFitted.at(4).toObject(),tRack));
  check(tOrange.contains("Printer V5 (T13)") && tOrange.contains("T3  Yellow  #FFFF00    55%") &&
        tOrange.contains("T4  Red  #FF0000    40%") && tOrange.contains("T8  White  #FFFFFF    5%"),
        "fish orange hover shows exact spool numbers and ratios");
  MixDialog tEditor(nullptr,tRack,tFitted);
  bool tFoundOrange = false;
  for (QComboBox *tBox : tEditor.findChildren<QComboBox *>())
    if (tBox->itemData(4,Qt::ToolTipRole).toString()==tOrange)
    {
      tBox->setCurrentIndex(4);
      tFoundOrange = tBox->toolTip()==tOrange;
    }
  check(tFoundOrange,"editor recipe tooltip follows selection");
  QJsonObject tTestMix = tFish.mixes.at(0).toObject();
  tTestMix["components"] = QJsonArray{QJsonObject{{"extruder",1},{"ratio",2}},
                                      QJsonObject{{"extruder",5},{"ratio",1}}};
  const QString tRelative = Studio::mixTip(tTestMix,tFish.colors,1,6,tFish.colors.value(6),true);
  check(tRelative.contains("Original V1") && tRelative.contains("66.67%") &&
        tRelative.contains("33.33%"),"normalize relative weights");
  tTestMix["kind"] = "gradient";
  tTestMix["components"] = QJsonArray{QJsonObject{{"extruder",1},{"position",0}},
                                      QJsonObject{{"extruder",5},{"position",1}}};
  const QString tStops = Studio::mixTip(tTestMix,tFish.colors,1,6,tFish.colors.value(6),true);
  check(tStops.contains("gradient height") && tStops.contains("100%"),"gradient stop heights");
  check(tMap.value(1)==13 && tMap.value(4)==14 && tMap.value(5)==15,"missing physical shades");
  check(tMap.value(2)==1 && tMap.value(3)==8,"keep exact black and white");
  tView.autoMatch(tFish,tFish.colors,ColorMix::Mode::Physical);
  check(tView.mixes().isEmpty(),"remove all virtual tools");
  for (int tTool : tView.mapping())
    check(tTool>=1 && tTool<=8,"physical tool range");
  tView.autoMatch(tFish,tFish.colors,ColorMix::Mode::All);
  for (int tTool : tView.mapping())
    check(tTool>8 && tTool<=8+tView.mixes().size(),"force all virtual");
  tView.history().undo();
  check(tView.mixes().isEmpty(),"restore physical only");
  tView.history().undo();
  check(tView.mixes()==tFitted && tView.mapping()==tMap,"restore needed mode");
  QJsonObject tCustom = tFish.mixes.at(0).toObject();
  tCustom.remove("id");
  const QJsonArray tManual{tCustom};
  check(ColorMix::fit(tFish,tFish.colors,tRack,tManual)==tManual,"protect manual blends");

  Comparison tReset(nullptr);
  const QJsonArray tOpening = ColorMix::fit(tFish,tFish.colors,tRack,tFish.mixes);
  const Mapping tDefault = Comparison::initialMapping(tFish,tFish.colors,tRack,tOpening);
  tReset.initializeMixes(tOpening);
  tReset.setColors(tFish.colors,tRack,tDefault);
  check(tDefault.value(1)==1 && tDefault.value(6)==9 && tDefault.value(9)==12,"opening tool IDs");
  tReset.autoMatch(tFish,tFish.colors,ColorMix::Mode::Needed);
  tReset.changeColor(1,false,Qt::magenta);
  const int tBefore = tReset.history().index();
  tReset.resetAndMatch(tFish,ColorMix::Mode::All);
  check(tReset.mixes().size()==9 && tReset.sourceColors()==tFish.colors &&
        tReset.history().index()==tBefore+1,"mode switch resets and matches in one step");
  tReset.history().undo();
  check(tReset.matchMode()==ColorMix::Mode::Needed && tReset.mapping()==tMap &&
        tReset.sourceColors().value(1)==QColor(Qt::magenta),"undo mode switch restores edits");
  tReset.history().redo();
  check(tReset.matchMode()==ColorMix::Mode::All && tReset.mixes().size()==9,"redo mode switch");
  tReset.resetAndMatch(tFish,ColorMix::Mode::Physical);
  check(tReset.mixes().isEmpty() && tReset.mapping().size()==9,"physical mode matches immediately");
  tReset.resetAndMatch(tFish,ColorMix::Mode::Needed);
  check(tReset.mixes()==tFitted && tReset.mapping()==tMap,"rebuild all needed blends");
  tReset.changeColor(1,false,Qt::magenta);
  check(tReset.resetMapping(tFish) && tReset.mixes()==tOpening && tReset.mapping()==tDefault &&
        tReset.sourceColors()==tFish.colors && tReset.printerColors()==tRack,"reset fish plate");
  check(!tReset.resetMapping(tFish),"no redundant reset step");
  tReset.history().undo();
  check(tReset.mapping()==tMap && tReset.mixes()==tFitted &&
        tReset.sourceColors().value(1)==QColor(Qt::magenta),"undo reset in one step");
  tReset.history().redo();
  tReset.autoMatch(tFish,tFish.colors,ColorMix::Mode::Physical);
  check(tReset.mixes().isEmpty() && tReset.resetMapping(tFish) && tReset.mixes()==tOpening,
        "reset restores imported recipes after physical match");
  tReset.autoMatch(tFish,tFish.colors,ColorMix::Mode::All);
  check(tReset.resetMapping(tFish) && tReset.mapping()==tDefault,"reset all virtual");
  tReset.setScene(Scene(),PartEdits{{41,2}});
  tReset.setColors(tFish.colors,tRack,tDefault);
  check(tReset.resetMapping(tFish) && tReset.edits().isEmpty(),"reset part assignment");
  tReset.history().undo();
  check(tReset.edits().value(41)==2,"restore part assignment on undo");

  tReset.resetAndMatch(tFish,ColorMix::Mode::Physical);
  check(tReset.edits().isEmpty(),"mode change clears part overrides");
  tReset.history().undo();
  check(tReset.edits().value(41)==2,"undo mode change restores overrides");
  Comparison tSingle(nullptr);
  tSingle.setColors(tFish.colors,Palette{{1,Qt::black}},tDefault);
  bool tRejected = false;
  try { tSingle.resetAndMatch(tFish,ColorMix::Mode::All); }
  catch (const std::exception &) { tRejected = true; }
  check(tRejected && tSingle.matchMode()==ColorMix::Mode::Needed &&
        tSingle.history().count()==0 && tSingle.mapping()==tDefault,"failed switch is atomic");

  // No imported ColorMix metadata. Duplicate targets can share a new recipe.
  const Palette tPlain{{1,QColor("#FF8000")},{2,QColor("#FF8000")},{3,QColor("#010101")}};
  const ColorMix::Plan tNew = ColorMix::match(Project(),tPlain,tRack,{},{},ColorMix::Mode::Needed);
  check(tNew.mixes.size()==1 && tNew.map.value(1)==9 && tNew.map.value(2)==9 &&
        tNew.map.value(3)==1,"create and reuse a missing blend, keep near-black physical");
  const PartEdits tParts{{47,13},{48,2}};
  const ColorMix::Plan tPinned = ColorMix::match(tFish,tFish.colors,tRack,tFitted,tParts,
                                                 ColorMix::Mode::All);
  check(tPinned.edits.value(48)==2 && tPinned.mixes.at(tPinned.edits.value(47)-9)==tFitted.at(4),
        "part assignments follow recipes when virtual slots move");
  const ColorMix::Plan tClear = ColorMix::match(tFish,tFish.colors,tRack,tFitted,tParts,
                                                ColorMix::Mode::Physical);
  check(tClear.edits.size()==1 && tClear.edits.value(48)==2,"clear only virtual part overrides");
  const ColorMix::Plan tOne = ColorMix::match(Project(),tPlain,Palette{{1,Qt::red}},{},{},
                                              ColorMix::Mode::Needed);
  check(tOne.mixes.isEmpty() && tOne.map.value(1)==1,"one-spool fallback");
}

/** Reusing labels must preserve disjoint regions, volume boundaries and
 * tool changes, even when another scene has the same number of faces. */
void checkPartIndex()
{
  const QVector3D a(0, 0, 0), b(1, 0, 0), c(0, 1, 0), d(1, 1, 0), e(2, 1, 0);
  Scene tScene;
  tScene.faces = {Face{a, b, c, 1, 1, 1}, Face{b, c, d, 1, 2, 1},
                  Face{d, e, QVector3D(2, 2, 0), 1, 3, 1}, Face{a, b, c, 2, 4, 1},
                  Face{a, b, c, 1, 5, 5}};
  PartIndex tIndex;
  const QBitArray tPair = tIndex.select(tScene, 0);
  check(tPair.count(true) == 2 && tIndex.select(tScene, 1) == tPair, "shared edge");
  for (int i : {2, 3, 4})
  {
    const QBitArray tSingle = tIndex.select(tScene, i);
    check(tSingle.count(true) == 1 && tSingle.testBit(i), "isolated region");
  }
  Scene tNext = tScene;
  tNext.faces[4].volume = 1;
  check(tIndex.select(tNext, 4).count(true) == 3, "stale component labels");
  tNext.faces[0].leaf = 5;
  check(tIndex.select(tNext, 4).isEmpty(), "shared paint leaf");
}

/** Exercise the subdivision ordering, nested transforms and inherited tool. */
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
  tScene.read(tMesh,
              "<config><object id='1'><metadata key='extruder' value='6'/></object></config>");
  check(tScene.faces.size() == 18, "subdivision count");
  check(tScene.connectedPart(0).isEmpty(), "linked copies must not be edited together");
  const int tIds[] = {1, 2, 8, 1, 6, 8, 3, 2, 1};
  for (int i = 0; i < 18; ++i)
    check(tScene.faces[i].tool == tIds[i % 9], "child color");
  check(tScene.faces[0].a == QVector3D(4, 5, 0) && tScene.faces[1].a == QVector3D(3, 4, 0),
        "split orientation and transforms");
  tMesh.replace("v3=\"2\"", "v3=\"20\"");
  tScene.read(tMesh, QByteArray());
  check(tScene.faces.isEmpty() && !tScene.warning.isEmpty(), "faulty mesh warning");
}
QImage pane(Comparison &aWidget, int aPane)
{
  QImage tImage = aWidget.grab().toImage();
  if (gpuRequired() && !aWidget.usingGpu())
    throw std::runtime_error("GPU required but renderer used CPU");
  int w = (aWidget.width() - 8) / 2;
  return tImage.copy(aPane * (w + 8), 36, w, aWidget.height() - 40);
}
/** Supply both positions so synthetic events are independent of the real cursor. */
void sendMouse(Comparison &aView, QEvent::Type aType, QPoint aPoint, Qt::MouseButton aButton,
               Qt::MouseButtons aButtons)
{
  const QPointF tGlobal = aView.mapToGlobal(aPoint);
  QMouseEvent tEvent(aType, QPointF(aPoint), tGlobal, aButton, aButtons, Qt::NoModifier);
  QApplication::sendEvent(&aView, &tEvent);
}

void click(Comparison &aView, QPoint aPoint)
{
  sendMouse(aView, QEvent::MouseButtonPress, aPoint, Qt::LeftButton, Qt::LeftButton);
  sendMouse(aView, QEvent::MouseButtonRelease, aPoint, Qt::LeftButton, Qt::NoButton);
}

/** Locate the centers of the blue and yellow sample bars from their rendered pixels. */
QPoint barCenter(const QImage &aImage, bool aBlue)
{
  QRect tBounds;
  for (int y = 0; y < aImage.height(); ++y)
    for (int x = 0; x < aImage.width(); ++x)
    {
      QColor c = aImage.pixelColor(x, y);
      if (aBlue ? (c.red() < 10 && c.blue() > 125)
                : (c.red() > 170 && c.green() > 140 && c.blue() < 40))
        tBounds |= QRect(x, y, 1, 1);
    }
  check(!tBounds.isEmpty(), "sample bar not visible");
  return tBounds.center();
}

/** The two bars can be edited independently even when a reset is undone. */
void checkPartHistory(const Project &aProject, const Palette &aRack, Mapping aMap,
                      const QString &aOutput)
{
  Comparison tView(nullptr);
  tView.resize(808, 320);
  tView.setScene(aProject.scene);
  tView.setColors(aProject.colors, aRack, aMap);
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
  check(tSaved.scene.faces.at(0).tool == 6 && tSaved.scene.faces.at(12).tool == 2,
        "saved file does not reflect undo");
  tHistory.redo();
  check(pane(tView, 1) == tBoth, "redo did not restore preview");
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
  tView.setColors(aProject.colors, aRack, aMap);
  tHistory.undo();
  check(tView.partTarget() == 4, "undo should use current source default");
  tView.setScene(aProject.scene);
  check(!tHistory.canUndo() && !tHistory.canRedo() && tView.edits().isEmpty(),
        "new scene retained history");
}

/** Color history must be independent of mapping snapshots, even when an
 * unassigned source color is corrected or the spool rack changes. */
void checkColorHistory(const Project &aProject, Palette aRack, Mapping aMap)
{
  Comparison tView(nullptr);
  tView.resize(808, 320);
  tView.setScene(aProject.scene);
  tView.setColors(aProject.colors, aRack, aMap);
  QUndoStack &tHistory = tView.history();
  const QImage tOriginal = pane(tView, 0);
  const QImage tPrinter = pane(tView, 1);
  tView.changeColor(1, false, QColor("#B01D4A"));
  const QImage tChanged = pane(tView, 0);
  check(tOriginal != tChanged && pane(tView, 1) == tPrinter, "source swatch changed printer");
  tView.changeColor(1, true, QColor("#23AC68"));
  const QImage tSpool = pane(tView, 1);
  check(tSpool != tPrinter && pane(tView, 0) == tChanged, "printer swatch changed source");
  Mapping tNext = aMap;
  tNext[1] = 2;
  tNext[2] = 1;
  tView.changeMapping(tNext, "Auto-match colors");
  check(tHistory.count() == 3, "expected two colors and one map");
  tHistory.undo();
  check(tView.mapping() == aMap && pane(tView, 1) == tSpool, "mapping undo changed spool");
  tHistory.undo();
  check(pane(tView, 1) == tPrinter && pane(tView, 0) == tChanged, "printer undo");
  tView.changeColor(1, true, aRack.value(1));
  tView.changeColor(1, false, QColor());
  check(tHistory.count() == 3 && tHistory.canRedo(),
        "unchanged or canceled color discarded redo");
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
  Palette tUnknown = aProject.colors;
  tUnknown[1] = QColor();
  tView.setScene(aProject.scene);
  tView.setColors(tUnknown, aRack, aMap);
  QImage tGray = pane(tView, 0);
  tView.changeColor(1, false, QColor(Qt::black));
  check(pane(tView, 0) != tGray, "unknown color treated as black");
  tHistory.undo();
  check(pane(tView, 0) == tGray, "unknown color not restored");

  const Palette tPartial{{1,QColor("#566677")},{2,QColor("#E63004")},
                         {3,QColor()},{150,QColor(Qt::red)}};
  const int tBefore = tHistory.index();
  check(tView.restoreAuthorColors(tPartial)==2 && tHistory.index()==tBefore+1,
        "restore known source colors in one step");
  Palette tExpected = tUnknown;
  tExpected[1] = tPartial.value(1);
  tExpected[2] = tPartial.value(2);
  check(tView.sourceColors()==tExpected && tView.mapping()==aMap &&
        tView.printerColors()==aRack && pane(tView,1)==tPrinter,"restore changed destinations");
  tHistory.undo();
  check(tView.sourceColors()==tUnknown && pane(tView,0)==tGray,"undo author colors");
  check(!tView.restoreAuthorColors(tUnknown) && tHistory.canRedo(),"no-op lost redo");
  tHistory.redo();
  check(tView.sourceColors()==tExpected,"redo author colors");
}

/** Exercise mixed actions, including a manual merge and one batch match. */
void checkMappingHistory(const Project &aProject, const Palette &aRack, Mapping aMap,
                         const QString &aOutput)
{
  Comparison tView(nullptr);
  tView.resize(808, 320);
  tView.setScene(aProject.scene);
  tView.setColors(aProject.colors, aRack, aMap);
  QUndoStack &tHistory = tView.history();
  tView.setPartMode(true);
  click(tView, barCenter(pane(tView, 0), true) + QPoint(0, 36));
  tView.assignPart(6);
  tView.selectTool(0, false);
  Mapping tManual = aMap;
  tManual[2] = 3;
  tView.changeMapping(tManual, "dropdown");
  Mapping tWhole = tManual;
  tWhole[1] = 8;
  tView.changeMapping(tWhole, "whole tool");
  QImage tBefore = pane(tView, 1);
  Palette tReverse;
  for (int i = 1; i <= 8; ++i)
    tReverse[i] = aRack.value(9 - i);
  Mapping tMatch = Project::match(aProject.colors, tReverse);
  tView.changeMapping(tMatch, "Auto-match colors");
  check(tHistory.count() == 4 && tView.mapping() == tMatch && tView.destination(0) == 6,
        "batch match must retain part edits");
  tHistory.undo();
  check(tView.mapping() == tWhole && pane(tView, 1) == tBefore, "undo all matched rows");
  tView.changeMapping(tWhole, "unchanged");
  check(tHistory.canRedo(), "no-op discarded match");
  tView.setColors(aProject.colors, tReverse, tView.mapping());
  tHistory.redo();
  check(tView.mapping() == tMatch, "redo match snapshot");
  tHistory.undo();
  tHistory.undo();
  check(tView.mapping() == tManual && tView.destination(0) == 6, "undo whole assignment");
  aProject.save(aOutput, tView.mapping(), tReverse, tView.edits());
  Project tSaved = Project::load(aOutput);
  check(tSaved.scene.faces.at(0).tool == 6 && tSaved.scene.faces.at(12).tool == 3,
        "save must use restored defaults plus overrides");
  tHistory.undo();
  check(tView.mapping() == aMap && tView.destination(0) == 6, "undo dropdown");
  tHistory.undo();
  check(tView.edits().isEmpty() && !tHistory.canUndo(), "undo part after mapping edits");
  tHistory.redo();
  tView.changeMapping(tWhole, "new edit");
  check(!tHistory.canRedo() && tHistory.count() == 2, "discard previous branch");
  tView.setScene(aProject.scene);
  check(tHistory.count() == 0, "history leaked across projects");
}

/** High and non-contiguous source IDs must render and pick independently of rack IDs. */
void checkHighSources(Scene aScene, const Palette &aRack, Mapping aMap)
{
  Palette tColors = aRack;
  for (Face &f : aScene.faces)
    if (f.tool == 1)
      f.tool = 150;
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

void checkSelection(Comparison &aView, const QImage &aOriginal)
{
  QPoint tOne = barCenter(aOriginal, true);
  QPoint tTwo = barCenter(aOriginal, false);
  QPoint tOffset(0, 36);
  QPoint tMapped((aView.width() + 8) / 2, 36);
  QImage tBefore = pane(aView, 1);
  click(aView, tOne + tOffset);
  check(aView.selectedTool() == 1 && !aView.printerSelection(), "source pick");
  check(pane(aView, 0).pixel(tOne) == aOriginal.pixel(tOne) &&
            pane(aView, 0).pixel(tTwo) != aOriginal.pixel(tTwo) &&
            pane(aView, 1).pixel(tTwo) != tBefore.pixel(tTwo),
        "source isolation");
  click(aView, tOne + tMapped);
  check(aView.selectedTool() == 2 && aView.printerSelection(), "printer pick");
  check(pane(aView, 0).pixel(tOne) == aOriginal.pixel(tOne) &&
            pane(aView, 0).pixel(tTwo) == aOriginal.pixel(tTwo) &&
            pane(aView, 1).pixel(tTwo) == tBefore.pixel(tTwo) && pane(aView, 1) != tBefore,
        "merged tool highlighting");
  click(aView, QPoint(8, 46));
  check(!aView.selectedTool() && pane(aView, 0) == aOriginal && pane(aView, 1) == tBefore,
        "clear on background");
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
/** Verify cooperative cancellation and a fresh, complete retry. */
class Probe : public LoadProgress
{
public:
  struct Canceled
  {
  };
  int last = -1;
  bool cancel = true;
  void report(int aPercent, const QString &aStage) override
  {
    if (aPercent < last || aPercent > 100 || aStage.isEmpty())
      throw std::logic_error("Invalid progress update");
    last = aPercent;
    if (cancel && aPercent >= 25)
      throw Canceled();
  }
};

/** Rocket has one volume. Its red nose and three separate fins share source 3.
 * Check both the live image and the actual paint stream after a save. */
void checkPartMapping(const QString &aPath, const Palette &aRack, const QString &aOutput)
{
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
  tProbe.last = -1;
  tProbe.cancel = false;
  Project tProject = Project::load(aPath, &tProbe);
  check(tProbe.last >= 98, "preview prepared");
  Mapping tMap = {{1, 1}, {2, 2}, {3, 3}, {4, 4}};
  Comparison tView(nullptr);
  tView.resize(808, 320);
  tView.setScene(tProject.scene);
  tView.setColors(tProject.colors, aRack, tMap);
  tView.setPartMode(true);
  QImage tOriginal = pane(tView, 0);
  QPoint tHit;
  for (int y = 0; y < tOriginal.height() && tHit.isNull(); ++y)
    for (int x = 0; x < tOriginal.width(); ++x)
    {
      QColor c = tOriginal.pixelColor(x, y);
      if (c.red() > 136 && c.green() < 65)
      {
        tHit = QPoint(x, y + 40);
        break;
      }
    }
  check(!tHit.isNull(), "nose not visible");
  click(tView, tHit);
  check(tView.hasPart() && tView.selectedTool() == 3, "nose pick");
  tView.assignPart(6);
  check(tView.edits().size() == 960 && tView.partTarget() == 6, "wrong region size");
  tView.selectTool(0, false);
  check(tOriginal == pane(tView, 0), "local edit changed original");
  tProject.save(aOutput, tMap, aRack, tView.edits());
  Project tSaved = Project::load(aOutput);
  int tNose = 0, tFins = 0;
  for (int i = 0; i < tProject.scene.faces.size(); ++i)
  {
    const Face &f = tProject.scene.faces.at(i);
    int tActual = tSaved.scene.faces.at(i).tool;
    if (f.tool == 3 && f.a.z() >= 60)
    {
      ++tNose;
      check(tActual == 6, "nose was not saved");
    }
    else
    {
      if (f.tool == 3)
        ++tFins;
      check(tActual == f.tool, "unrelated surface changed");
    }
  }
  check(tNose == 960 && tFins == 72, "fixture changed");
  Comparison tReload(nullptr);
  tReload.resize(tView.size());
  tReload.setScene(tSaved.scene);
  tReload.setColors(tSaved.colors, aRack, tMap);
  check(pane(tView, 1) == pane(tReload, 0), "part preview differs after reopen");
  click(tView, tHit + QPoint(408, 0));
  check(tView.printerSelection() && tView.selectedTool() == 6, "mapped part pick");
  click(tView, tHit);
  tView.assignPart(3);
  check(tView.edits().isEmpty(), "release override");
  tView.assignPart(7);
  Palette tSmall = {{1, Qt::red}, {2, Qt::blue}};
  Palette tSources = tProject.colors;
  tSources[3] = Qt::green;
  tView.configure(tSources, tSmall);
  check(tView.edits().isEmpty() && tView.mapping().value(3) == 0 &&
            tView.mapping().value(2) == 2, "removed tools must not remain assigned");
  tView.history().undo();
  check(tView.sourceColors() == tProject.colors && tView.printerColors() == aRack &&
            tView.mapping() == tMap && tView.edits().values().contains(7), "undo tool count");
  tView.history().redo();
  check(tView.printerColors() == tSmall && tView.edits().isEmpty(), "redo tool count");
  tView.history().undo();
  tView.clearParts();
  check(tView.edits().isEmpty() && !tView.hasPart(), "reset overrides");
  Palette tLarge = aRack;
  for (int i = 9; i <= Project::MaxTools; ++i)
    tLarge[i] = QColor::fromHsv((i*19)%360, 190, 200);
  tView.configure(tProject.colors, tLarge);
  click(tView, tHit);
  tView.assignPart(36);
  tView.history().undo();
  check(tView.edits().isEmpty(),"undo T36");
  tView.history().redo();
  check(tView.partTarget() == 36, "high printer tool pick");
  tView.selectTool(0, false);
  tProject.save(aOutput, tMap, tLarge, tView.edits());
  Project tLargeSaved = Project::load(aOutput);
  check(tLargeSaved.used.contains(36) && tLargeSaved.colors.size() == Project::MaxTools, "tool 36 export");
  tReload.setScene(tLargeSaved.scene);
  tReload.setColors(tLargeSaved.colors, tLarge, tMap);
  check(pane(tView, 1) == pane(tReload, 0), "tool 36 part preview after reopen");

  const QJsonArray tMixes = QJsonDocument::fromJson(R"([{"kind":"fullspectrum","components":[
      {"extruder":1,"ratio":0.6},{"extruder":2,"ratio":0.4}]}])").array();
  tView.changeMixes(tMixes);
  tView.history().undo();
  check(tView.mixes().isEmpty(),"undo virtual extruder");
  tView.history().redo();
  click(tView,tHit);
  tView.assignPart(37);
  check(tView.partTarget()==37,"select virtual extruder");
  const int tHovered = tView.visibleFace(tHit+QPoint(408,0),true);
  check(tHovered >= 0 && tView.destination(tHovered)==37 && tView.partTarget()==37,
        "hover respects the virtual part override without changing selection");
  tMap[2] = 37;
  tView.changeMapping(tMap,"virtual assignment");
  tView.configure(tProject.colors,aRack);
  check(tView.mapping().value(2)==9 && tView.edits().values().contains(9),"renumber virtual tool");
  tView.history().undo();
  tView.selectTool(0,false);
  tProject.save(aOutput,tView.mapping(),tLarge,tView.edits(),nullptr,tView.mixes());
  const Project tMixed = Project::load(aOutput);
  tReload.setScene(tMixed.scene);
  tReload.setColors(tMixed.colors,tLarge,tMap);
  check(tMixed.used.contains(37) && pane(tView,1)==pane(tReload,0),"ColorMix preview after reopen");
}
} // namespace
int main(int argc, char **argv)
{
  QApplication tApp(argc, argv);
  try
  {
#if defined(INDX_METAL) || defined(INDX_D3D11) || defined(INDX_OPENGL)
    if (gpuRequired())
      checkGpuDepth();
#endif
    Project tImported;
    tImported.printerId = "My custom printer";
    check(PrinterTarget::originalPreset(tImported).isEmpty(),"unknown printer fallback");
    tImported.printerModel = "COREONE_INDX8T";
    tImported.printerVariant = "HF0.4";
    const QString tPreset = PrinterTarget::originalPreset(tImported);
    check(tPreset == "Prusa CORE One INDX 8T HF0.4 nozzle","match model and variant");
    PrinterButton tButton(nullptr);
    tButton.setPrinter(true,tImported.printerId,tPreset,true);
    check(tButton.isEnabled() && tButton.accessibleName().contains(tImported.printerId),
          "printer photo action");
    TargetPicker tUnknown(nullptr,tImported.printerId,tPreset,true);
    check(tUnknown.selection().isEmpty(),"avoid guessing an unrecognized nozzle");
    tImported.printerId = "Ultimaker S3";
    tImported.printerModel.clear();
    TargetPicker tLate(nullptr,tImported.printerId,PrinterTarget::originalPreset(tImported));
    tLate.show();
    tApp.processEvents();
    QListWidget *tList = tLate.findChild<QListWidget *>();
    check(tList && tList->currentItem() && tList->currentItem()->isSelected() &&
          tList->viewport()->rect().contains(tList->visualItemRect(tList->currentItem()).center()),
          "scroll to and highlight original printer");
    tLate.close();
    TargetPicker tPicker(nullptr,"Original printer","Prusa CORE One INDX 8T HF0.4 nozzle");
    check(tPicker.selection()=="Prusa CORE One INDX 8T HF0.4 nozzle","selected nozzle");
    QComboBox *tVariants = tPicker.findChild<QComboBox *>();
    check(tVariants && tVariants->count()==4,"group INDX nozzle variants");
    tVariants->setCurrentIndex(0);
    check(tPicker.selection()=="Prusa CORE One INDX 8T 0.25 nozzle","change nozzle");
    tPicker.findChild<QLineEdit *>()->setText("Snapmaker");
    check(tPicker.selection().isEmpty(),"hidden selection");
    tPicker.keep();
    check(tPicker.result()==QDialog::Accepted && tPicker.selection().isEmpty(),"keep source printer");
    checkPaint();
    checkPartIndex();
    checkFishBlends();
    Project tProject = Project::load(tApp.arguments().at(1));
    const QImage tThumbnail = Comparison::thumbnail(tProject.scene,tProject.colors);
    check(!tThumbnail.isNull() && Comparison::thumbnail(Scene(),Palette()).isNull(),
          "plate thumbnail requires visible geometry");
    bool tColored = false;
    for (int y = 0; y < tThumbnail.height() && !tColored; ++y)
      for (int x = 0; x < tThumbnail.width() && !tColored; ++x)
        tColored = tThumbnail.pixelColor(x,y).saturation() > 0;
    check(tColored,"plate thumbnail uses source colors");
    check(tProject.scene.faces.size() == 96, "sample triangles");
    Palette tRack = tProject.colors;
    Mapping tMap;
    for (int i = 1; i <= 8; ++i)
      tMap[i] = i;
    Comparison tView(nullptr);
    tView.resize(808, 320);
    PaintCounter tFrames;
    QObject::connect(&tView, &Comparison::previewsPainted, &tFrames, &PaintCounter::record);
    tView.setScene(tProject.scene);
    tView.setColors(tProject.colors, tRack, tMap);
    QTemporaryDir tHistoryDir;
    // The first face must win equal depth ties across every render strip.
    Scene tOverlap;
    tOverlap.faces.append(Face{QVector3D(), QVector3D(1, 0, 0), QVector3D(0, 1, 0), 1, 1, 1});
    Comparison tStrips(nullptr);
    tStrips.resize(408, 200);
    tStrips.setScene(tOverlap);
    tStrips.setColors(tProject.colors, tRack, tMap);
    const QImage tReference = pane(tStrips, 0);
    Face tBehind = tOverlap.faces.constFirst();
    tBehind.tool = 2;
    for (int i = 1; i < 4096; ++i)
      tOverlap.faces.append(tBehind);
    tStrips.setScene(tOverlap);
    tStrips.setColors(tProject.colors, tRack, tMap);
    check(tReference == pane(tStrips, 0) && tReference == pane(tStrips, 1), "strip coverage");
    checkHighSources(tProject.scene, tRack, tMap);
    checkColorHistory(tProject, tRack, tMap);
    checkMappingHistory(tProject, tRack, tMap, tHistoryDir.filePath("mixed.3mf"));
    checkPartHistory(tProject, tRack, tMap, tHistoryDir.filePath("undo.3mf"));
    check(tFrames.count == 0, "preview reported before painting");
    QImage tOriginal = pane(tView, 0);
    check(tFrames.count == 1, "missing first frame notification");
    check(tOriginal == pane(tView, 1), "identity views");
    tMap[1] = 2;
    tView.setColors(tProject.colors, tRack, tMap);
    check(tOriginal == pane(tView, 0) && tOriginal != pane(tView, 1), "only target changes");
    checkSelection(tView, tOriginal);
    QTemporaryDir tDir;
    checkPartMapping(QFileInfo(tProject.path).dir().filePath("Rocket.3mf"), tRack,
                     tDir.filePath("nose.3mf"));
    QString tOutput = tDir.filePath("mapped.3mf");
    tProject.save(tOutput, tMap, tRack);
    Project tMapped = Project::load(tOutput);
    check(tMapped.scene.faces.size() == 96, "saved mesh");
    for (int i = 0; i < 96; ++i)
    {
      int tId = tProject.scene.faces.at(i).tool;
      check(tId == i / 12 + 1 && tMapped.scene.faces.at(i).tool == tMap[tId],
            "preview and saved assignments differ");
    }
    // Both bars now inherit tool 2. Add paint to the first volume only.
    Mapping tIdentity;
    for (int i = 1; i <= 8; ++i)
      tIdentity[i] = i;
    QBitArray tBar = tMapped.scene.connectedPart(0);
    check(tBar.count(true) == 12, "volume boundary");
    PartEdits tEdits;
    for (int i = 0; i < tBar.size(); ++i)
      if (tBar.testBit(i))
        tEdits[tMapped.scene.faces.at(i).leaf] = 8;
    QString tBars = tDir.filePath("local.3mf");
    tMapped.save(tBars, tIdentity, tRack, tEdits);
    Project tRepainted = Project::load(tBars);
    for (int i = 0; i < 96; ++i)
      check(tRepainted.scene.faces.at(i).tool == (i < 12 ? 8 : tMapped.scene.faces.at(i).tool),
            "inherited assignment changed");
    Comparison tReload(nullptr);
    tReload.resize(tView.size());
    tReload.setScene(tMapped.scene);
    tReload.setColors(tMapped.colors, tRack, tMap);
    check(pane(tView, 1) == pane(tReload, 0), "saved pixels differ");
    tMap[1] = 1;
    tView.setColors(tProject.colors, tRack, tMap);
    sendMouse(tView, QEvent::MouseMove, QPoint(50, 20), Qt::NoButton, Qt::LeftButton);
    check(pane(tView, 0) != tOriginal && pane(tView, 0) == pane(tView, 1),
          "orbit synchronization");
    tView.resetView();
    check(pane(tView, 0) == tOriginal, "reset view");
    check(tFrames.count == 1, "redrawing a scene completed the load twice");
    Scene tUnavailable;
    tUnavailable.warning = "Preview unavailable";
    tView.setScene(tUnavailable);
    check(tFrames.count == 1, "warning reported before painting");
    tView.grab();
    check(tFrames.count == 2, "preview warning did not complete the load");
  }
  catch (const std::exception &e)
  {
    std::cerr << e.what() << std::endl;
    return 1;
  }
  return 0;
}

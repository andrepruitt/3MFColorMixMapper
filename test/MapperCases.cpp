// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file MapperCases.cpp */

#include "ColorMix.hpp"
#include "BedPlacement.hpp"
#include "ObjSize.hpp"
#include "Filament.hpp"
#include "PaintCodec.hpp"
#include "PartIndex.hpp"
#include "PrinterTarget.hpp"
#include "ProfileTransfer.hpp"
#include "StudioModel.hpp"
#include <QtTest/QtTest>
#include <QTemporaryDir>

#ifndef QVERIFY_THROWS_EXCEPTION
#define QVERIFY_THROWS_EXCEPTION(type, expression) QVERIFY_EXCEPTION_THROWN(expression, type)
#endif

namespace ColorMapper
{
namespace
{
/** Create a temporary OBJ or sidecar used by one importer test. */
QString objFile(const QTemporaryDir &aDir, const QString &aName, const QByteArray &aData)
{
   QFile tFile(aDir.filePath(aName));
   if (!tFile.open(QIODevice::WriteOnly) || tFile.write(aData) != aData.size())
   {
      throw std::runtime_error("Cannot create OBJ fixture.");
   }
   return tFile.fileName();
}
/** Return a physical or gradient component. */
QJsonObject component(int aId, double aValue, bool aGradient = false)
{
   return QJsonObject{{"extruder", aId}, {aGradient ? "position" : "ratio", aValue}};
}
/** Compose one recipe without invoking production validation. */
QJsonObject recipe(const QJsonArray &aParts, bool aGradient = false)
{
   return QJsonObject{{"id", 3}, {"kind", aGradient ? "gradient" : "fullspectrum"}, {"components", aParts}};
}
/** Build a compact two-spool reference rack. */
Palette rack()
{
   return Palette{{1, Qt::red}, {2, Qt::blue}};
}
/** Return a valid, asymmetric test blend. */
QJsonObject blend()
{
   return recipe({component(1, 2), component(2, 1)});
}
/** Encode a two-spool file and replace its virtual entries with a test payload. */
void decode(const QJsonArray &aRecipes)
{
   Project tResult;
   QJsonObject tFile = ColorMix::encode(rack(), {});
   tFile["virtual_extruders"] = aRecipes;
   ColorMix::decode(tResult, QJsonDocument(tFile).toJson());
}
/** Build a pair of triangles with a shared edge in opposite directions. */
Scene pair()
{
   Scene tScene;
   tScene.mFaces = {Face{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 1, 1, 1}, Face{{1, 0, 0}, {0, 0, 0}, {0, -1, 0}, 1, 2, 1}};
   return tScene;
}
/** Resolve a component path against the in-archive model location. */
StudioImport::Reference reference(const QString &aPath, const QString &aMatrix = QString())
{
   QXmlStreamAttributes tAttributes;
   tAttributes.append("objectid", "17");
   tAttributes.append("path", aPath);
   tAttributes.append("transform", aMatrix);
   return StudioImport::Reference("3d/assembly.model", tAttributes);
}
/** Make a complete export item including retained, inactive tools. */
QJsonObject profile()
{
   Palette tPalette;
   for (int tId = 1; tId <= Project::MaxTools; ++tId)
   {
      tPalette[tId] = Qt::green;
   }
   PrinterProfiles tProfiles;
   tProfiles.mPrinters.append(PrinterProfile{"Test", "custom", 2, tPalette, QString()});
   return QJsonObject::fromVariantMap(tProfiles.toVariantMap()).value("printers").toArray().at(0).toObject();
}
/** Construct a local catalog with an explicit source and record count. */
QByteArray catalog(const QJsonArray &aRows)
{
   return QJsonDocument(QJsonObject{{"source", "openprinttag"},
                                    {"version", 1},
                                    {"entryCount", int(aRows.size())},
                                    {"lastSynced", "2026-02-01T12:00:00Z"},
                                    {"entries", aRows}})
       .toJson();
}
/** Provide a minimal complete catalog record. */
QJsonObject spool()
{
   return QJsonObject{{"id", "a"}, {"hex", "#009BC3"}, {"name", "Cyan"}, {"material", "PLA"}, {"brand", "Sample"}};
}
/** Shared check for invalid catalog records. */
void rejectCatalog(const QJsonArray &aRows)
{
   QVERIFY_THROWS_EXCEPTION(std::runtime_error, Filament::Catalog::parse(catalog(aRows), "openprinttag"));
}
} // namespace

/** Each slot is independently selectable by CTest. */
class MapperCases final : public QObject
{
   Q_OBJECT
private slots:
   //------------------------------------------------------------------------------
   /** @brief Keep the original option until a known target or explicit mode overrides it. */
   //------------------------------------------------------------------------------
   void towerDefaults()
   {
      Project tProject;
      const QByteArray tInput = "; wipe_tower = 1\n; wipe_tower_width = 45\n";
      QCOMPARE(BedPlacement::plan(tProject).settings(tInput), tInput);
      tProject.mOutputTarget = "Prusa CORE One INDX 8T HF0.4 nozzle";
      const QByteArray tSaved = BedPlacement::plan(tProject).settings(tInput);
      QVERIFY(tSaved.contains("wipe_tower = 0") && tSaved.contains("wipe_tower_width = 45"));
      QVERIFY(!tSaved.contains("wipe_tower = 1"));
      tProject.mOutputTarget = "Original Prusa MK4S MMU3 0.4 nozzle";
      QVERIFY(BedPlacement::plan(tProject).settings({}).contains("wipe_tower = 1"));
      tProject.mOutputTarget = "Original Prusa XL - 2T Input Shaper 0.4 nozzle";
      QVERIFY(BedPlacement::plan(tProject).settings({}).contains("wipe_tower = 1"));
   }

   //------------------------------------------------------------------------------
   /** @brief Explicit modes must normalize duplicate options even without a preset. */
   //------------------------------------------------------------------------------
   void towerOverride()
   {
      Project tProject;
      tProject.mOutputTower = WipeTowerMode::Enabled;
      const QByteArray tResult = BedPlacement::plan(tProject).settings("wipe_tower=0\n; wipe_tower = 0\n");
      QCOMPARE(tResult.count("wipe_tower"), 1);
      QVERIFY(tResult.contains("wipe_tower = 1"));
      tProject.mOutputTower = WipeTowerMode::Disabled;
      QVERIFY(BedPlacement::plan(tProject).settings(tResult).contains("wipe_tower = 0"));
   }

   //------------------------------------------------------------------------------
   /** @brief Enable a tower in an OBJ conversion with no original print settings. */
   //------------------------------------------------------------------------------
   void towerConversion()
   {
      QTemporaryDir tDir;
      Project tProject = Project::load(objFile(tDir, "tower.obj", "v 0 0 0\nv 5 0 0\nv 0 5 0\nf 1 2 3\n"));
      tProject.mOutputTarget = "Original Prusa XL - 2T Input Shaper 0.4 nozzle";
      tProject.mOutputTower = WipeTowerMode::Enabled;
      tProject.save(tProject.suggestedName(), {{1, 1}}, rack());
      const Project tSaved = Project::load(tProject.suggestedName());
      QCOMPARE(tSaved.mBedSettings.value("wipe_tower"), QString("1"));
      QVERIFY(tSaved.mBedSettings.contains("wipe_tower_x"));
      tProject.mOutputTower = WipeTowerMode::Disabled;
      tProject.save(tProject.suggestedName(), {{1, 1}}, rack());
      const Project tOff = Project::load(tProject.suggestedName());
      QCOMPARE(tOff.mBedSettings.value("wipe_tower"), QString("0"));
      QVERIFY(!tOff.mBedSettings.contains("wipe_tower_x"));
   }

   //------------------------------------------------------------------------------
   /** @brief Changing XL to INDX centers an assembly as one rigid group. */
   //------------------------------------------------------------------------------
   void centerBuild()
   {
      Project tProject;
      tProject.mPrinterModel = "XL5IS";
      tProject.mScene.mFaces.append(Face{{10, 10, 0}, {30, 10, 0}, {20, 20, 1}, 1, 1, 1});
      tProject.mScene.mFaces.append(Face{{50, 30, 0}, {90, 30, 0}, {50, 40, 1}, 1, 2, 2});
      QVERIFY(BedPlacement::plan(tProject).mDelta.isNull());
      tProject.mOutputTarget = "Prusa CORE One INDX 8T HF0.4 nozzle";
      const BedPlacement tPlan = BedPlacement::plan(tProject);
      QCOMPARE(tPlan.mDelta, QPointF(74, 77.5));
      QXmlStreamAttributes tAttrs;
      tAttrs.append("transform", "0 2 0 -2 0 0 0 0 2 20 30 7");
      tPlan.translate(tAttrs);
      QCOMPARE(tAttrs.value("transform").toString(), QString("0 2 0 -2 0 0 0 0 2 94 107.5 7"));
      tProject.mPrinterModel = "COREONE_INDX8T";
      QVERIFY(BedPlacement::plan(tProject).mDelta.isNull());
   }

   //------------------------------------------------------------------------------
   /** @brief Convert millimeter bed dimensions to native build units. */
   //------------------------------------------------------------------------------
   void inchBuild()
   {
      Project tProject;
      tProject.mPrinterModel = "XL5IS";
      tProject.mBedSettings["unit"] = "inch";
      tProject.mOutputTarget = "Prusa CORE One INDX 8T HF0.4 nozzle";
      tProject.mScene.mFaces.append(Face{{0, 0, 0}, {2, 0, 0}, {0, 2, 1}, 1, 1, 1});
      const BedPlacement tPlan = BedPlacement::plan(tProject);
      QVERIFY(qAbs((tPlan.mDelta.x() + 1) * 25.4 - 124.) < .0001);
      QXmlStreamAttributes tAttrs;
      tPlan.translate(tAttrs);
      QCOMPARE(tAttrs.value("transform").toString().split(' ').size(), 12);
   }

   //------------------------------------------------------------------------------
   /** @brief Recover an already retargeted fish with obsolete XL coordinates. */
   //------------------------------------------------------------------------------
   void relocateFish()
   {
      Project tProject;
      tProject.mPrinterModel = "COREONE_INDX8T";
      tProject.mOutputTarget = "Prusa CORE One INDX 8T HF0.4 nozzle";
      tProject.mOutputTower = WipeTowerMode::Enabled;
      tProject.mBedSettings["wipe_tower"] = "1";
      tProject.mBedSettings["wipe_tower_y"] = "307";
      tProject.mScene.mFaces.append(Face{{112, 206, 0}, {265, 206, 0}, {180, 281, 150}, 1, 1, 1});
      const BedPlacement tPlan = BedPlacement::plan(tProject);
      QVERIFY(tPlan.mMoveTower);
      QVERIFY(112 + tPlan.mDelta.x() >= 0 && 265 + tPlan.mDelta.x() < tPlan.mTower.x());
      QVERIFY(206 + tPlan.mDelta.y() >= 0 && 281 + tPlan.mDelta.y() <= 205);
      QVERIFY(tPlan.mTower.x() + 60 <= 248 && tPlan.mTower.y() + 60 <= 205);
      const QByteArray tXml = tPlan.towerXml("<wipe_tower_information bed_idx='0' position_y='307'/>", tProject);
      BedPlacement().towerXml(tXml, tProject);
      QCOMPARE(tProject.mBedSettings.value("xml_y").toDouble(), tPlan.mTower.y());
      const QByteArray tConfig = tPlan.settings("; wipe_tower_y = 307\n; wipe_tower = 1\n");
      QCOMPARE(tConfig.count("wipe_tower_y = "), 1);
      QVERIFY(tConfig.contains("; wipe_tower_y = " + QByteArray::number(tPlan.mTower.y())));
   }

   //------------------------------------------------------------------------------
   /** @brief Try the rear strip before rejecting a build that cannot fit. */
   //------------------------------------------------------------------------------
   void towerClearance()
   {
      Project tProject;
      tProject.mPrinterModel = "XL5IS";
      tProject.mOutputTarget = "Prusa CORE One INDX 8T HF0.4 nozzle";
      tProject.mOutputTower = WipeTowerMode::Enabled;
      tProject.mBedSettings["wipe_tower"] = "1";
      tProject.mScene.mFaces.append(Face{{0, 0, 0}, {220, 0, 0}, {0, 100, 1}, 1, 1, 1});
      const BedPlacement tPlan = BedPlacement::plan(tProject);
      QVERIFY(tPlan.mTower.y() > tPlan.mDelta.y() + 100);
      tProject.mScene.mFaces[0].mC.setY(200);
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, BedPlacement::plan(tProject));
      tProject.mOutputTower = WipeTowerMode::Disabled;
      QVERIFY(!BedPlacement::plan(tProject).mMoveTower);
      tProject.mBedSettings["wipe_tower"] = "0";
      tProject.mScene.mFaces[0].mB.setX(260);
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, BedPlacement::plan(tProject));
   }

   //------------------------------------------------------------------------------
   /** @brief Prefer declared source units and reject unrelated comments. */
   //------------------------------------------------------------------------------
   void objDeclaredUnits()
   {
      QCOMPARE(ObjSize::declaration("# Units: millimetres"), QString("mm"));
      QCOMPARE(ObjSize::declaration("# File units=inches"), QString("in"));
      QCOMPARE(ObjSize::declaration("# unit cm"), QString("cm"));
      QCOMPARE(ObjSize::declaration("# units = meters"), QString("m"));
      QCOMPARE(ObjSize::declaration("# Model units: feet"), QString("ft"));
      QVERIFY(ObjSize::declaration("# object 10 mm").isEmpty());
      const ObjSize tDeclared{QVector3D(0.05f, 0.15f, 0.1f), "mm"};
      QCOMPARE(tDeclared.suggested(), QString("mm"));
      QCOMPARE(ObjSize::factor("ft"), 304.8);
      QCOMPARE(ObjSize::factor("in"), 25.4);
   }
   //------------------------------------------------------------------------------
   /** @brief Estimate meters for a small Tripo export and retain ordinary mm dimensions. */
   //------------------------------------------------------------------------------
   void objEstimate()
   {
      const ObjSize tBottle{QVector3D(0.070407f, 0.15f, 0.027108f), QString()};
      const ObjSize tMetric{QVector3D(12, 50, 0), QString()};
      QCOMPARE(tBottle.suggested(), QString("m"));
      QCOMPARE(tMetric.suggested(), QString("mm"));
      QCOMPARE(ObjSize::factor(tBottle.suggested()), 1000.0);
   }
   /** Preserve material boundaries inside a single shell through a real Prusa save. */
   void objMaterialRoundTrip()
   {
      QTemporaryDir tDir;
      objFile(tDir, "my colors.mtl", "newmtl Hot red\nKd 1 0 0\nnewmtl Cold\nKd 0 0 255\n");
      const QString tPath = objFile(tDir, "mixed.ObJ",
         "mtllib my colors.mtl\no Prism\ng Front\nv 0 0 0\nv 10 0 0\nv 0 10 0\nv 0 0 10\nvn 0 0 -1\n"
         "usemtl Hot red\nf 1//1 3//1 2//1\nusemtl Cold\nf -4 -3 -1\nf 2 3 4\nf 3 1 4\n");
      const Project tModel = Project::load(tPath);
      QCOMPARE(tModel.mFormat, Project::Wavefront);
      QCOMPARE(tModel.mMaterialNames.value(1), QString("Hot red"));
      QVERIFY(tModel.mConvertedParts.contains("Prism / Front"));
      QCOMPARE(tModel.mColors, rack());
      QCOMPARE(tModel.mScene.mFaces.size(), 4);
      QCOMPARE(tModel.suggestedName(), tDir.filePath("mixed_mapped.3mf"));
      tModel.save(tModel.suggestedName(), {{1, 2}, {2, 1}}, rack());
      const Project tResult = Project::load(tModel.suggestedName());
      QCOMPARE(tResult.mFormat, Project::Prusa);
      QCOMPARE(tResult.mScene.mFaces.size(), 4);
      QCOMPARE(tResult.mScene.mFaces[0].mTool, 2);
      QCOMPARE(tResult.mScene.mFaces[1].mTool, 1);
      QCOMPARE(tResult.mColors, rack());
   }
   /** Preserve vertex regions and verify a many-to-one remap. */
   void objVertexColors()
   {
      QTemporaryDir tDir;
      const Project tModel = Project::load(objFile(tDir, "vertex.obj",
          "v 0 0 0 1 0 0\nv 4 0 0 0 255 0 255\nv 0 4 0 0 0 1\nf 1 2 3\n"));
      QCOMPARE(tModel.mColors.value(2), QColor(Qt::green));
      QCOMPARE(tModel.mScene.mFaces.size(), 4);
      QCOMPARE(tModel.mUsed.size(), 3);
      tModel.save(tModel.suggestedName(), {{1, 1}, {2, 1}, {3, 2}}, rack());
      QCOMPARE(Project::load(tModel.suggestedName()).mUsed.size(), 2);
   }
   /** The first byte in each ZBrush entry is a mask. */
   void objZBrush()
   {
      QTemporaryDir tDir;
      const Project tModel = Project::load(objFile(tDir, "mask.obj",
          "v 0 0 0\nv 1 0 0\nv 0 1 0\n#MRGB FF11223300112233\n#MRGB 77112233\nf 1 2 3\n"));
      QCOMPARE(tModel.mColors.value(1).name(), QString("#112233"));
   }
   /** UV origin, negative texture indices, tint and relative texture paths. */
   void objTexture()
   {
      QTemporaryDir tDir;
      QVERIFY(QDir(tDir.path()).mkdir("maps"));
      QImage tImage(2, 2, QImage::Format_RGB32);
      tImage.fill(Qt::blue);
      tImage.setPixel(0, 1, qRgb(255, 0, 0));
      QVERIFY(tImage.save(tDir.filePath("maps/my map.png")));
      objFile(tDir, "maps/paint.mtl", "newmtl Paint\nKd 0.5 1 1\nmap_Kd -clamp on my map.png\n");
      const Project tModel = Project::load(objFile(tDir, "uv.obj",
          "mtllib maps/paint.mtl\nusemtl Paint\nv 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0.1 0.1\nvt 0.9 0.9\nf 1/-2 2/1 3/2\n"));
      QCOMPARE(tModel.mColors.value(1), QColor(128, 0, 0));
      QCOMPARE(tModel.mColors.value(2), QColor(Qt::blue));
      tModel.save(tModel.suggestedName(), {{1, 1}, {2, 2}}, tModel.mColors);
      QCOMPARE(Project::load(tModel.suggestedName()).mColors, tModel.mColors);
   }
   /** Keep the cutout and winding when triangulating a concave polygon. */
   void objConcave()
   {
      QTemporaryDir tDir;
      const Project tModel = Project::load(objFile(tDir, "concave.obj",
          "v 0 0 0\nv 4 0 0\nv 4 4 0\nv 2 1 0\nv 0 4 0\nf 1 2 3 4 5\n"));
      QCOMPARE(tModel.mScene.mFaces.size(), 3);
      float tArea = 0;
      for (const Face &tFace : tModel.mScene.mFaces)
      {
         const float tCross = QVector3D::crossProduct(tFace.mB-tFace.mA, tFace.mC-tFace.mA).z();
         QVERIFY(tCross > 0);
         tArea += tCross * 0.5f;
      }
      QCOMPARE(tArea, 10.0f);
      QVERIFY(tModel.mColors.isEmpty());
      QVERIFY(tModel.mSuggestedColors.value(1).isValid());
   }
   /** Missing or external materials must never appear as author colors. */
   void objLocalMaterials()
   {
      QTemporaryDir tDir;
      QVERIFY(QDir(tDir.path()).mkdir("mesh"));
      objFile(tDir, "external.mtl", "newmtl Red\nKd 1 0 0\n");
      const Project tModel = Project::load(objFile(tDir, "mesh/test.obj",
         "mtllib ../external.mtl absent.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl Red\nf 1 2 3\n"));
      QVERIFY(tModel.mColors.isEmpty());
      QVERIFY(tModel.mImportNote.contains("Missing"));
      QCOMPARE(tModel.mMaterialNames.value(1), QString("Red"));
   }
   /** Reject broken indices and empty meshes before creating a project. */
   void objInvalid()
   {
      QTemporaryDir tDir;
      const QByteArray tPoints("v 0 0 0\nv 1 0 0\nv 0 1 0\n");
      for (const QByteArray &tFace : QList<QByteArray>{"f 0 1 2", "f 1 2 -4", "f 1/2 2 3", "f 1 2", "l 1 2"})
      {
         const QString tPath = objFile(tDir, "bad.obj", tPoints + tFace);
         QVERIFY_THROWS_EXCEPTION(std::runtime_error, Project::load(tPath));
      }
   }
   /** Exercise high paint IDs and the bounded palette for dense scans. */
   void objPaletteLimit()
   {
      QTemporaryDir tDir;
      QByteArray tData;
      for (int tI = 0; tI < 256; ++tI)
      {
         const QByteArray tRgb = " " + QByteArray::number(tI) + " 128 255\n";
         tData += "v 0 0 0" + tRgb + "v 1 0 0" + tRgb + "v 0 1 0" + tRgb + "f -3 -2 -1\n";
         if (tI == 31)
         {
            const Project tExact = Project::load(objFile(tDir, "exact.obj", tData));
            QCOMPARE(tExact.mUsed.size(), 32);
            QCOMPARE(tExact.mScene.mFaces.last().mTool, 32);
         }
      }
      const Project tModel = Project::load(objFile(tDir, "scan.obj", tData));
      QVERIFY(tModel.mImportNote.contains("reduced"));
      QVERIFY(tModel.mUsed.size() <= 255);
      QCOMPARE(tModel.mScene.mFaces.size(), 256);
   }
   /** Preserve source identity when duplicate colors tie. */
   void duplicateSpools()
   {
      const Palette tSame{{1, Qt::blue}, {2, Qt::blue}};
      QCOMPARE(Project::match(tSame, tSame), Mapping({{1, 1}, {2, 2}}));
   }
   /** One empty position must not renumber a loaded slot. */
   void missingMiddleSlot()
   {
      const Palette tRack{{1, Qt::blue}, {2, QColor()}, {3, Qt::red}};
      QCOMPARE(Project::match({{240, Qt::red}}, tRack).value(240), 3);
   }
   /** Do not silently reuse a spool for a failed one-to-one match. */
   void insufficientSpools()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, Project::match(rack(), {{1, Qt::blue}, {2, QColor()}}));
   }
   /** No choice is possible without a destination. */
   void emptyRack()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, Project::match(rack(), {}));
   }
   /** The largest supported virtual tool is a usable destination. */
   void destinationLimit()
   {
      Palette tRack;
      for (int tI = 1; tI <= 255; ++tI)
      {
         tRack[tI] = Qt::blue;
      }
      tRack[255] = Qt::red;
      QCOMPARE(Project::match({{1, Qt::red}}, tRack).value(1), 255);
      tRack[256] = Qt::white;
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, Project::match(rack(), tRack));
   }
   /** Reject an unknown source on the many-to-one path. */
   void unknownSharedSource()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, Project::match({{1, Qt::red}, {2, QColor()}}, {{1, Qt::red}}));
   }
   /** Unknown colors have no implicit nearest neighbor. */
   void unknownNearest()
   {
      QCOMPARE(Project::nearestTool(QColor(), rack()), 0);
      QCOMPARE(Project::nearestTool(Qt::red, {{1, QColor()}}), 0);
   }
   /** Suggestions are local to the preview. */
   void suggestedPalette()
   {
      Project tProject;
      tProject.mColors = rack();
      tProject.mSuggestedColors[3] = Qt::yellow;
      QCOMPARE(tProject.previewColors().value(3), QColor(Qt::yellow));
      QVERIFY(!tProject.mColors.contains(3));
   }
   /** Physical mode removes virtual overrides but keeps real edits. */
   void physicalOverrides()
   {
      const ColorMix::Plan tPlan =
          ColorMix::match(Project(), rack(), rack(), {blend()}, {{2, 3}, {4, 1}}, ColorMix::Mode::Physical);
      QCOMPARE(tPlan.mEdits, PartEdits({{4, 1}}));
      QVERIFY(tPlan.mMixes.isEmpty());
   }
   /** Exact matches in automatic mode need no extra recipes. */
   void exactMatch()
   {
      const ColorMix::Plan tPlan = ColorMix::match(Project(), rack(), rack(), {}, {}, ColorMix::Mode::Needed);
      QVERIFY(tPlan.mMixes.isEmpty());
      QCOMPARE(tPlan.mMap, Mapping({{1, 1}, {2, 2}}));
   }
   /** An excluded rack cannot produce a physical match. */
   void disabledRack()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error,
                               ColorMix::match(Project(), rack(), {{1, QColor()}}, {}, {}, ColorMix::Mode::Needed));
   }
   /** A forced blend needs distinct colors. */
   void identicalIngredients()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, ColorMix::match(Project(), rack(), {{1, Qt::red}, {2, Qt::red}}, {},
                                                                   {}, ColorMix::Mode::All));
   }
   /** Preserve proportions when all weights scale together. */
   void normalizedWeights()
   {
      QCOMPARE(ColorMix::preview(blend(), rack()),
               ColorMix::preview(recipe({component(1, 20), component(2, 10)}), rack()));
   }
   /** Linked edits must follow a recipe after an unused predecessor is dropped. */
   void renumberPinnedRecipe()
   {
      const ColorMix::Plan tPlan =
          ColorMix::match(Project(), rack(), rack(), {blend(), blend()}, {{19, 4}}, ColorMix::Mode::Needed);
      QCOMPARE(tPlan.mEdits.value(19), 3);
      QCOMPARE(int(tPlan.mMixes.size()), 1);
   }
   /** Gradient endpoints have equal influence at zero and one. */
   void gradientAverage()
   {
      const QJsonObject tGradient = recipe({component(1, 0, true), component(2, 1, true)}, true);
      QCOMPARE(ColorMix::preview(tGradient, rack()),
               ColorMix::preview(recipe({component(1, 1), component(2, 1)}), rack()));
   }
   /** A gradient may return to its starting color. */
   void gradientReturn()
   {
      QVERIFY(
          ColorMix::valid({recipe({component(1, 0, true), component(2, .5, true), component(1, 1, true)}, true)}, 2));
   }
   /** Position order is strict. */
   void repeatedStop()
   {
      QVERIFY(!ColorMix::valid({recipe({component(1, .5, true), component(2, .5, true)}, true)}, 2));
   }
   /** A recipe cannot refer to a virtual tool as an ingredient. */
   void recursiveRecipe()
   {
      QVERIFY(!ColorMix::valid({recipe({component(1, 1), component(3, 1)})}, 2));
   }
   /** Reject repeated spool entries in a fixed blend. */
   void duplicateIngredient()
   {
      QVERIFY(!ColorMix::valid({recipe({component(1, 1), component(1, 2), component(2, 1)})}, 2));
   }
   /** Reject mixed ratio and position encodings. */
   void ambiguousIngredient()
   {
      QJsonObject tFirst = component(1, 1);
      tFirst["position"] = 0;
      QVERIFY(!ColorMix::valid({recipe({tFirst, component(2, 1)})}, 2));
   }
   /** Enforce the limit on fixed ingredients. */
   void tooManyIngredients()
   {
      QVERIFY(!ColorMix::valid({recipe({component(1, 1), component(2, 1), component(3, 1), component(4, 1)})}, 4));
   }
   /** Validate both signed and oversized weights. */
   void weightBounds()
   {
      for (int tValue : {-1, 0, 101})
      {
         QVERIFY(!ColorMix::valid({recipe({component(1, tValue), component(2, 1)})}, 2));
      }
      QVERIFY(ColorMix::valid({recipe({component(1, 100), component(2, 1)})}, 2));
   }
   /** Inverted height intervals are invalid. */
   void reversedHeight()
   {
      QJsonObject tMix = blend();
      tMix["minz"] = 4;
      tMix["maxz"] = 2;
      QVERIFY(!ColorMix::valid({tMix}, 2));
   }
   /** Height limits must be JSON numbers. */
   void malformedHeight()
   {
      QJsonObject tMix = blend();
      tMix["minz"] = "1mm";
      QVERIFY(!ColorMix::valid({tMix}, 2));
   }
   /** Disallow a future unsupported recipe type. */
   void unknownRecipe()
   {
      QJsonObject tMix = blend();
      tMix["kind"] = "other";
      QVERIFY(!ColorMix::valid({tMix}, 2));
   }
   /** Decode must reject colliding virtual IDs. */
   void duplicateVirtualId()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, decode({blend(), blend()}));
   }
   /** The virtual ID space starts after the physical rack. */
   void physicalIdCollision()
   {
      QJsonObject tMix = blend();
      tMix["id"] = 2;
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, decode({tMix}));
   }
   /** Recover a missing virtual preview from the recipe. */
   void missingBlendColor()
   {
      QJsonObject tRoot = ColorMix::encode(rack(), {});
      tRoot["virtual_extruders"] = QJsonArray{blend()};
      Project tProject;
      ColorMix::decode(tProject, QJsonDocument(tRoot).toJson());
      QCOMPARE(tProject.mColors.value(3), ColorMix::preview(blend(), rack()));
      QCOMPARE(tProject.mMixInputs, QSet<int>({1, 2}));
   }
   /** Opposite winding does not break an edge. */
   void reversedEdge()
   {
      PartIndex tIndex;
      QCOMPARE(tIndex.select(pair(), 1).count(true), 2);
   }
   /** A corner alone is insufficient for connected paint. */
   void vertexContact()
   {
      Scene tScene = pair();
      tScene.mFaces[1].mA = QVector3D(-1, 0, 0);
      QCOMPARE(tScene.connectedPart(0).count(true), 1);
   }
   /** Distinct volumes have independent assignments. */
   void volumeBoundary()
   {
      Scene tScene = pair();
      tScene.mFaces[1].mVolume = 2;
      QCOMPARE(tScene.connectedPart(1).count(true), 1);
   }
   /** Reuse of an index after a tool edit invalidates the previous region. */
   void changedMesh()
   {
      PartIndex tIndex;
      Scene tScene = pair();
      QCOMPARE(tIndex.select(tScene, 0).count(true), 2);
      tScene.mFaces[1].mTool = 2;
      QCOMPARE(tIndex.select(tScene, 0).count(true), 1);
      QVERIFY(tIndex.select(tScene, 1).testBit(1));
   }
   /** Reject linked copies with the same paint leaf. */
   void linkedLeaves()
   {
      Scene tScene = pair();
      tScene.mFaces[1].mLeaf = 1;
      QVERIFY(tScene.connectedPart(0).isEmpty());
   }
   /** Do not select a nearby shell through a narrow gap. */
   void separatedEdge()
   {
      Scene tScene = pair();
      tScene.mFaces[1].mA.setZ(.00001f);
      QCOMPARE(tScene.connectedPart(0).count(true), 1);
   }
   /** Out-of-bounds clicks return an empty mask. */
   void invalidFace()
   {
      PartIndex tIndex;
      QVERIFY(tIndex.select(pair(), -1).isEmpty());
      QVERIFY(tIndex.select(pair(), 2).isEmpty());
   }
   /** Resolve a relative model reference and its translation. */
   void relativeComponent()
   {
      const StudioImport::Reference tRef = reference("Objects/Part.MODEL", "1 0 0 0 1 0 0 0 1 4 5 6");
      QCOMPARE(tRef.mFile, QString("3d/objects/part.model"));
      QCOMPARE(tRef.mMatrix.map(QVector3D(1, 1, 1)), QVector3D(5, 6, 7));
   }
   /** Absolute package paths start at the archive root. */
   void absoluteComponent()
   {
      QCOMPARE(reference("/Other/Item.model").mFile, QString("other/item.model"));
   }
   /** Never resolve a model outside the package. */
   void escapedComponent()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, reference("../../part.model"));
   }
   /** External and non-model paths are invalid. */
   void incompatiblePath()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, reference("file:part.model"));
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, reference("sub\\part.model"));
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, reference("part.xml"));
   }
   /** Require all twelve finite transform coefficients. */
   void invalidMatrix()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, reference("part.model", "1 2 3"));
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, reference("part.model", "1 0 0 0 1 0 0 0 1 0 0 nan"));
   }
   /** Check version parsing separately from round trips. */
   void paintVersions()
   {
      QVERIFY(PaintCodec::version(" 2 ") == PaintCodec::Extended);
      QVERIFY(PaintCodec::version("0") == PaintCodec::Legacy);
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, PaintCodec::version("3"));
   }
   /** Read lowercase hex in reverse without consuming adjacent data. */
   void reverseDigits()
   {
      int tCursor = 2;
      QCOMPARE(PaintCodec::digit("af", tCursor), 15);
      QCOMPARE(PaintCodec::digit("af", tCursor), 10);
      QCOMPARE(tCursor, 0);
   }
   /** Reject overlong Studio continuation sequences. */
   void paintContinuation()
   {
      int tCursor = 20;
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, PaintCodec::leaf(12, QString(20, 'F'), tCursor, PaintCodec::Studio));
   }
   /** Validate hidden slot keys and strict booleans. */
   void hiddenSlotMetadata()
   {
      QVERIFY(Filament::valid({{"36", QJsonObject{{"eligible", false}}}}));
      QVERIFY(!Filament::valid({{"01", QJsonObject()}}));
      QVERIFY(!Filament::valid({{"0", QJsonObject()}}));
   }
   /** Reject oversized and multiline names. */
   void unsafeLabel()
   {
      QVERIFY(!Filament::valid({{"1", QJsonObject{{"name", "a\nb"}}}}));
      QVERIFY(!Filament::valid({{"1", QJsonObject{{"name", QString(161, 'x')}}}}));
   }
   /** Validate transmission distance units and bounds. */
   void distanceLimits()
   {
      QVERIFY(Filament::valid({{"1", QJsonObject{{"td", .01}}}}));
      QVERIFY(!Filament::valid({{"1", QJsonObject{{"td", 0}}}}));
      QVERIFY(!Filament::valid({{"1", QJsonObject{{"td", "4 mm"}}}}));
   }
   /** Reject unknown slot fields at the profile boundary. */
   void unknownField()
   {
      QJsonObject tItem = profile();
      tItem["filaments"] = QJsonObject{{"1", QJsonObject{{"unknown", true}}}};
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, ProfileTransfer::decode(tItem, 1));
   }
   /** Missing catalog fields must not create incomplete spools. */
   void incompleteSpool()
   {
      for (const QString &tKey : spool().keys())
      {
         QJsonObject tRow = spool();
         tRow.remove(tKey);
         rejectCatalog({tRow});
      }
   }
   /** Never accept two descriptions for a single record ID. */
   void duplicateCatalogId()
   {
      rejectCatalog({spool(), spool()});
   }
   /** A valid local file can repair a damaged cache. */
   void repairCatalog()
   {
      QTemporaryDir tDir;
      QVERIFY(tDir.isValid());
      QFile tFile(tDir.filePath("local.json"));
      QVERIFY(tFile.open(QIODevice::WriteOnly));
      QCOMPARE(tFile.write("broken"), qint64(6));
      tFile.close();
      const QByteArray tData = catalog({spool()});
      QVERIFY(Filament::Catalog::install(tFile.fileName(), "openprinttag", tData));
      QCOMPARE(Filament::Catalog::read(tFile.fileName()), tData);
   }
   /** Guard the size limit before parsing an oversized catalog. */
   void catalogLimit()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error,
                               Filament::Catalog::parse(QByteArray(Filament::MaxBytes + 1, ' '), "openprinttag"));
   }
   /** A missing catalog cannot masquerade as an empty list. */
   void missingCatalog()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, Filament::Catalog::read(QString()));
   }
   /** Existing profiles without spool details remain readable. */
   void oldProfile()
   {
      QJsonObject tItem = profile();
      tItem.remove("filaments");
      const PrinterProfile tResult = ProfileTransfer::decode(tItem, 1);
      QVERIFY(tResult.mFilaments.isEmpty());
      QCOMPARE(int(tResult.mColors.size()), 36);
   }
   /** Wrong container type would silently lose tool details. */
   void invalidFilamentContainer()
   {
      QJsonObject tItem = profile();
      tItem["filaments"] = QJsonArray();
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, ProfileTransfer::decode(tItem, 1));
   }
   /** Test the full name length when allocating conflict suffixes. */
   void longProfileConflict()
   {
      ProfileTransfer::Import tDraft;
      const QString tName(64, 'a');
      PrinterProfile tEntry{tName, "custom", 2, rack(), QString()};
      tDraft.mProfiles.mPrinters.append(tEntry);
      tEntry.mColors[2] = Qt::cyan;
      QMap<QString, int> tNames{{tName, 0}};
      QCOMPARE(ProfileTransfer::merge(tDraft, tEntry, tNames), 1);
      QCOMPARE(tDraft.mProfiles.mPrinters.last().mName, QString(60, 'a') + " (2)");
      QCOMPARE(ProfileTransfer::merge(tDraft, tEntry, tNames), 1);
      QCOMPARE(tDraft.mSkipped, 1);
   }
   /** Refuse a profile export to a directory. */
   void unwritableExport()
   {
      QTemporaryDir tDir;
      QVERIFY(tDir.isValid());
      PrinterProfiles tProfiles;
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, ProfileTransfer::write(tDir.path(), tProfiles, true));
   }
   /** The original printer option must leave settings byte-identical. */
   void originalPrinter()
   {
      const QByteArray tSettings = "; printer_model = Custom\r\n";
      QCOMPARE(PrinterTarget::apply(tSettings, QString(), rack()), tSettings);
   }
   //------------------------------------------------------------------------------
   /** @brief The XL fish project must supply eight rows for an eight-tool INDX. */
   //------------------------------------------------------------------------------
   void fishWipeTower()
   {
      const QByteArray tSource = "; wipe_tower = 1\n; wiping_volumes_matrix = "
                                 "0,140,113,113,113,125,0,113,113,113,113,113,0,113,113,"
                                 "113,113,113,0,113,113,113,113,113,0\n; wiping_volumes_use_custom_matrix = 0\n";
      Palette tRack;
      for (int tI = 1; tI <= 8; ++tI)
      {
         tRack[tI] = Qt::blue;
      }
      const QByteArray tResult = PrinterTarget::apply(tSource, "Prusa CORE One INDX 8T HF0.4 nozzle", tRack);
      const QByteArray tKey = "; wiping_volumes_matrix = ";
      QCOMPARE(tResult.count(tKey), 1);
      const QList<QByteArray> tValues = tResult.mid(tResult.indexOf(tKey) + tKey.size()).split('\n').first().split(',');
      QCOMPARE(tValues.size(), 64);
      QCOMPARE(tValues.at(8), QByteArray("125"));
      QCOMPARE(tValues.at(7), QByteArray("140"));
      QCOMPARE(tValues.at(63), QByteArray("0"));
      QVERIFY(tResult.contains("wiping_volumes_use_custom_matrix = 0"));
   }

   //------------------------------------------------------------------------------
   /** @brief Shrinking a custom table must retain the correct row stride. */
   //------------------------------------------------------------------------------
   void smallerWipeTower()
   {
      const QByteArray tSource = "; wiping_volumes_matrix = 0,90,110,150,0,80,100,90,0\r\n";
      const QByteArray tExpected = "; wiping_volumes_matrix = 0,90,150,0\r\n";
      QCOMPARE(PrinterTarget::apply(tSource, {}, rack()), tExpected);
      QCOMPARE(PrinterTarget::apply(tExpected, {}, rack()), tExpected);
   }

   //------------------------------------------------------------------------------
   /** @brief Supply missing transitions only when the project requests a tower. */
   //------------------------------------------------------------------------------
   void missingWipeTable()
   {
      const QByteArray tSource = "; wipe_tower = 1\n; multimaterial_purging = 180\n";
      QCOMPARE(PrinterTarget::apply(tSource, {}, rack()), QByteArray("; wiping_volumes_matrix = 0,180,180,0\n") + tSource);
      const QByteArray tOff = "; wipe_tower = 0\n";
      QCOMPARE(PrinterTarget::apply(tOff, {}, rack()), tOff);
   }

   /** An unsupported preset must not be applied to a rack. */
   void missingPrinter()
   {
      QVERIFY_THROWS_EXCEPTION(std::runtime_error, PrinterTarget::apply({}, "Unknown", rack()));
   }
   /** Test recognition of an exact, case-insensitive nozzle ID. */
   void nozzleLookup()
   {
      Project tProject;
      tProject.mPrinterId = " prusa core one indx 8t hf0.4 nozzle ";
      const QString tId = PrinterTarget::originalPreset(tProject);
      QCOMPARE(tId, QString("Prusa CORE One INDX 8T HF0.4 nozzle"));
      QCOMPARE(PrinterTarget::count(tId), 8);
      QVERIFY(QFile::exists(PrinterTarget::image(tId)));
   }
};
} // namespace ColorMapper
QTEST_APPLESS_MAIN(ColorMapper::MapperCases)
#include "MapperCases.moc"
// UNCLASSIFIED

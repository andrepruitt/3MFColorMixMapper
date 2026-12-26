// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ProjectTests.cpp
 * @brief Check archive conversion, profiles and mapped output.
 * @date 2026-12-25
 *
 * @details Temporary fixtures allow both successful and rejected writes to be checked without touching
 *    the input models.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "ColorMix.hpp"
#include "Project.hpp"
#include "PrinterProfiles.hpp"
#include "ProfileTransfer.hpp"
#include <QFileInfo>
#include "PrinterTarget.hpp"
#include <QImage>
#include <QDomDocument>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
#include <zip.h>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Fail the test when an expectation is violated.
 *
 * @details Report a failed condition even when the build disables standard assertions.
 *
 * @param aTest Expected condition.
 * @param aMessage Failure diagnostic.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void check(bool aTest, const char *aMessage)
{
   if (!aTest)
   {
      throw std::runtime_error(aMessage);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise cancellation just before commit, including existing output.
 *
 * @details A requested interruption is tied to a specific stage, allowing the test to distinguish
 *    early cleanup from a completed write.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class SaveProbe : public LoadProgress
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Local cancellation marker used to unwind work at a progress checkpoint.
    *
    * @details The enclosing progress receiver throws this marker at a controlled checkpoint.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Stop
   {
   };
   int mLast = -1;
   int mStopAt = 100;
   bool mMapped = false, mCompressed = false, mVerified = false, mWritten = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Validate monotonic progress and simulate cancellation on request.
    *
    * @details The probe can interrupt a selected stage to check that the destination remains intact.
    *
    * @param aPercent Progress percentage.
    * @param aStage Human-readable operation stage.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void report(int aPercent, const QString &aStage) override
   {
      check(aPercent >= mLast && aPercent < 100 && !aStage.isEmpty(), "invalid save progress");
      mLast = aPercent;
      mMapped |= aStage.startsWith("Remapping");
      mCompressed |= aStage.startsWith("Compressing");
      mVerified |= aStage.startsWith("Verifying");
      mWritten |= aStage.startsWith("Writing");
      if (mLast >= mStopAt)
      {
         throw Stop();
      }
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Insert a named fixture entry into the test archive.
 *
 * @details The supplied byte buffer must stay alive until the fixture archive closes.
 *
 * @param aZip Writable archive.
 * @param aName Member path.
 * @param aValue Entry contents.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void add(zip_t *aZip, const char *aName, const QByteArray &aValue)
{
   zip_source_t *tSource = zip_source_buffer(aZip, aValue.constData(), aValue.size(), 0);
   check(tSource && zip_file_add(aZip, aName, tSource, 0) >= 0, "fixture write");
}

//------------------------------------------------------------------------------
/**
 * @brief Construct a minimal project with a custom paint tree.
 *
 * @details Keep unrelated archive content alongside the paint so pass-through behavior can be checked.
 *
 * @param aFile Test project path.
 * @param aPaint Encoded paint tree.
 * @param aExtended Whether to enable version two.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void create(const QString &aFile, QByteArray aPaint, bool aExtended = false)
{
   zip_t *tZip = zip_open(aFile.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "fixture creation");
   QByteArray tModel = "<model xmlns=\"urn:example\" xmlns:slic3rpe=\"urn:prusa\"><triangle "
                       "v1=\"1\" slic3rpe:mmu_segmentation=\"" +
                       aPaint + "\"/><triangle slic3rpe:mmu_segmentation=\"5C\"/></model>";
   if (aExtended)
   {
      tModel.replace("<triangle v1=", "<metadata name='slic3rpe:MmPaintingVersion'>2</metadata><triangle v1=");
   }
   QByteArray tConfig = "; filament_colour = #FF0000;#00FF00;#0000FF\n; perimeter_extruder = 1\n; "
                        "layer_height = 0.2\n";
   QByteArray tParts = "<config><object><metadata value='3' type='object' key='extruder'/><volume><metadata "
                       "key='extruder' type='volume' value='2'/><metadata key='extruder' type='volume' "
                       "value='0'/></volume></object></config>";
   QByteArray tAsset = "unchanged";
   add(tZip, "3D/3dmodel.model", tModel);
   add(tZip, "Metadata/Slic3r_PE_model.config", tParts);
   add(tZip, "Metadata/Slic3r_PE.config", tConfig);
   add(tZip, "Metadata/asset.bin", tAsset);
   check(zip_close(tZip) == 0, "fixture close");
}

//------------------------------------------------------------------------------
/**
 * @brief Extract one member for comparison with the expected serialized value.
 *
 * @details Read until the end of the member because large purge tables can exceed a single buffer.
 *
 * @param aFile Test project path.
 * @param aName Member path.
 *
 * @return Uncompressed bytes.
 */
//------------------------------------------------------------------------------
QByteArray readEntry(const QString &aFile, const char *aName)
{
   zip_t *tZip = zip_open(aFile.toUtf8(), ZIP_RDONLY, nullptr);
   check(tZip, "reopen");
   zip_file_t *tIn = zip_fopen(tZip, aName, 0);
   check(tIn, "missing member");
   QByteArray tResult;
   char tBuffer[4096];
   zip_int64_t tSize = 0;
   while ((tSize = zip_fread(tIn, tBuffer, sizeof(tBuffer))) > 0)
   {
      tResult.append(tBuffer, int(tSize));
   }
   check(tSize == 0 && !tResult.isEmpty(), "empty or unreadable member");
   zip_fclose(tIn);
   zip_discard(tZip);
   return tResult;
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise native placement with tower XML preceding the slicer config.
 *
 * @details The tower XML precedes the settings member to check independence from ZIP entry order.
 *
 * @param aDir Temporary directory for the fixture.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkBedExport(const QString &aDir)
{
   const QString tPath = aDir + "/xl-layout.3mf";
   const QString tOut = aDir + "/indx-layout.3mf";
   const QByteArray tModel = R"(<model unit="millimeter" xmlns:slic3rpe="urn:prusa">
      <resources><object id="1"><mesh><vertices>
      <vertex x="0" y="0" z="0"/><vertex x="20" y="0" z="0"/><vertex x="0" y="10" z="5"/>
      </vertices><triangles><triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="4"/>
      </triangles></mesh></object></resources><build>
      <item objectid="1" transform="1 0 0 0 1 0 0 0 1 200 250 3"/>
      <item objectid="1" transform="1 0 0 0 1 0 0 0 1 250 250 3"/></build></model>)";
   const QByteArray tTower = "<wipe_tower_information bed_idx='0' position_x='150' position_y='307' rotation_deg='30'/>";
   const QByteArray tConfig = "; printer_model = XL5IS\n; wipe_tower = 1\n; wipe_tower_width = 60\n"
                              "; wipe_tower_y = 307\n; filament_colour = #FF0000\n";
   zip_t *tZip = zip_open(tPath.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "placement fixture");
   add(tZip, "Metadata/Prusa_Slicer_wipe_tower_information.xml", tTower);
   add(tZip, "3D/3dmodel.model", tModel);
   add(tZip, "Metadata/Slic3r_PE.config", tConfig);
   check(zip_close(tZip) == 0, "placement fixture close");
   Project tProject = Project::load(tPath);
   tProject.mOutputTarget = "Prusa CORE One INDX 8T HF0.4 nozzle";
   Palette tRack;
   for (int tI = 1; tI <= 8; ++tI)
   {
      tRack[tI] = Qt::red;
   }
   tProject.save(tOut, {{1, 1}}, tRack);
   const Project tAutomatic = Project::load(tOut);
   check(tAutomatic.mBedSettings.value("wipe_tower") == "0" &&
             tAutomatic.mScene.mFaces.first().mA == QVector3D(89, 97.5, 3), "INDX reclaims tower space");
   tProject.mOutputTower = WipeTowerMode::Enabled;
   tProject.save(tOut, {{1, 1}}, tRack);
   const Project tSaved = Project::load(tOut);
   const QVector<Face> &tFaces = tSaved.mScene.mFaces;
   check(tFaces.size() == 2 && tFaces.first().mA == QVector3D(53, 97.5, 3) &&
             tFaces.last().mA == QVector3D(103, 97.5, 3), "translated instances");
   check(tSaved.mBedSettings.value("xml_y") == "6" && tSaved.mBedSettings.value("wipe_tower_y") == "6",
         "matching tower positions");
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise all three Prusa records in a single archive.
 *
 * @details Unpainted children inherit the part tool, and an explicit paint leaf overrides the part.
 *    Compare the file palette with inherited and explicit triangle assignments after reloading.
 *
 * @param aDir Temporary directory for the fixture.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPrusaColors(const QString &aDir)
{
   const QByteArray tMesh = R"(<model xmlns:slic3rpe="http://schemas.slic3r.org/3mf/2017/06">
    <resources><object id="7"><mesh><vertices><vertex x="0" y="0" z="0"/>
    <vertex x="1" y="0" z="0"/><vertex x="0" y="1" z="0"/></vertices><triangles>
    <triangle v1="0" v2="1" v3="2"/>
    <triangle v1="0" v2="1" v3="2"/>
    <triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="0C"/>
    <triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="1C01"/>
    </triangles></mesh></object></resources><build><item objectid="7"/></build></model>)";
   const QByteArray tParts = R"(<config><object id="7">
    <metadata type="object" key="extruder" value="1"/>
    <volume firstid="0" lastid="0"><metadata type="volume" key="extruder" value="0"/></volume>
    <volume firstid="1" lastid="3"><metadata type="volume" key="extruder" value="2"/></volume>
    </object></config>)";
   const QByteArray tExtruders = "; extruder_colour = #FF8000;\"\"; #3BC0EB ;invalid;#223344FF;#9900FF\r\n";
   const QByteArray tFilaments = "filament_colour = #111111;#DB5182;#333333;#9900FF;;#888888\r\n";
   const QString tFile = aDir + "/palette.3mf";
   for (int tI = 0; tI < 2; ++tI)
   {
      const QByteArray tConfig =
          (tI ? tExtruders + tFilaments : tFilaments + tExtruders) +
          "; perimeter_extruder = 5\r\n"
          "; layer_height = 0.10\r\n; first_layer_height = 0.30\r\n"
          "; filament_opacity = opaque;;25%\r\n; filament_transmission_distance = 1.2;4.8;bad\r\n";
      zip_t *tZip = zip_open(tFile.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
      check(tZip, "palette fixture");
      add(tZip, "3D/3dmodel.model", tMesh);
      add(tZip, "Metadata/Slic3r_PE_model.config", tParts);
      add(tZip, "Metadata/Slic3r_PE.config", tConfig);
      check(zip_close(tZip) == 0, "palette fixture close");
      const Project tProject = Project::load(tFile);
      check(tProject.mOptics.mHeight == .1 && tProject.mOptics.mOpacity.value(1) == 1 &&
                !tProject.mOptics.mOpacity.contains(2) && tProject.mOptics.mOpacity.value(3) == .25 &&
                tProject.mOptics.mDistance.value(2) == 4.8 && !tProject.mOptics.mDistance.contains(3),
            "Project optical settings");
      check(tProject.mExtruderColors.value(1) == QColor("#FF8000") &&
                tProject.mFilamentColors.value(1) == QColor("#111111"),
            "preserve both file palettes");
      check(tProject.mColors == Palette{{1, QColor("#FF8000")},
                                        {2, QColor("#DB5182")},
                                        {3, QColor("#3BC0EB")},
                                        {4, QColor("#9900FF")},
                                        {5, QColor("#223344")},
                                        {6, QColor("#9900FF")}},
            "per-slot color priority and gaps");
      check(tProject.mObjectTools == QSet<int>{1} && tProject.mVolumeTools == QSet<int>{2} &&
                tProject.mPaintTools == QSet<int>({3, 4}) && tProject.mFeatureTools == QSet<int>{5} &&
                tProject.mUsed == QSet<int>({1, 2, 3, 4, 5}),
            "Prusa assignment sources and unused color");
      const QVector<Face> &tFaces = tProject.mScene.mFaces;
      check(tFaces.size() == 5 && tFaces.at(0).mTool == 1 && tFaces.at(1).mTool == 2 && tFaces.at(2).mTool == 3 &&
                tFaces.at(3).mTool == 2 && tFaces.at(4).mTool == 4,
            "object, part, paint and split inheritance");
      const Palette tRack{{1, QColor("#FF8000")}, {2, QColor("#DB5182")}};
      const QString tOutput = aDir + "/palette_mapped.3mf";
      tProject.save(tOutput, Mapping{{1, 2}, {2, 1}, {3, 2}, {4, 1}, {5, 1}}, tRack);
      const Project tSaved = Project::load(tOutput);
      check(tSaved.mExtruderColors == tRack && tSaved.mFilamentColors == tRack &&
                tSaved.mScene.mFaces.at(0).mTool == 2 && tSaved.mScene.mFaces.at(1).mTool == 1 &&
                tSaved.mScene.mFaces.at(2).mTool == 2,
            "round-trip Prusa palettes and assignments");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Standard property tables use local zero-based indices.
 *
 * @details Cura positions are zero-based too, but can be present without any embedded colors. Exercise
 *    material and color group references independently of a slicer-specific palette.
 *
 * @param aDir Temporary directory for the fixture.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkOtherFormats(const QString &aDir)
{
   const QString tPath = aDir + "/materials.3mf";
   const QString tOut = aDir + "/converted-colors.3mf";
   const QByteArray tStart =
       R"(<model xmlns:c="urn:materials" xmlns:cura="http://software.ultimaker.com/xml/cura/3mf/2015/10"><resources>)";
   const QByteArray tMesh = R"(<mesh><vertices><vertex x="0" y="0" z="0"/>
    <vertex x="1" y="0" z="0"/><vertex x="0" y="1" z="0"/></vertices>
    <triangles><triangle v1="0" v2="1" v3="2"/>)";
   const QByteArray tEnd = R"(</triangles></mesh></object></resources><build><item objectid="3"/></build></model>)";
   const QByteArray tModel = tStart + R"(<basematerials id="9"><base displaycolor="#FFFFFF"/>
      <base displaycolor="#102030FF"/></basematerials><c:colorgroup id="7">
      <c:color color="#334455"/><c:color color="#667788"/></c:colorgroup>
      <object id="3" pid="9" pindex="1">)" +
                             tMesh +
                             R"(<triangle v1="0" v2="1" v3="2" pid="7" pindex="0"/>
         <triangle v1="0" v2="1" v3="2" pid="7" p1="1" p2="0" p3="1"/>)" +
                             tEnd;
   // Construct a minimal archive so the property records control the entire test.
   zip_t *tZip = zip_open(tPath.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "standard archive");
   add(tZip, "3D/3dmodel.model", tModel);
   check(zip_close(tZip) == 0, "standard fixture");
   const Project tProject = Project::load(tPath);
   const QVector<Face> &tFaces = tProject.mScene.mFaces;
   check(tProject.mFormat == Project::Standard && tProject.mVertexColors &&
             tProject.mColors.value(2) == QColor("#102030") && tProject.mColors.value(3) == QColor("#334455") &&
             tProject.mUsed == QSet<int>({2, 3, 4}),
         "material group IDs and indices");
   check(tFaces.size() == 6 && tFaces.at(0).mTool == 2 && tFaces.at(1).mTool == 3 && tFaces.at(2).mTool == 4 &&
             tFaces.at(3).mTool == 4 && tFaces.at(4).mTool == 3 && tFaces.at(5).mTool == 4,
         "standard corner paint");
   const Palette tRack{{1, QColor("#FF0000")}, {2, QColor("#0000FF")}};
   tProject.save(tOut, Mapping{{2, 1}, {3, 2}, {4, 1}}, tRack, PartEdits{{1, 2}});
   check(Project::load(tOut).mScene.mFaces.at(0).mTool == 2, "standard part export");
   QByteArray tBad = tModel;
   tBad.replace("pindex=\"0\"", "pindex=\"9\"");
   tZip = zip_open(tPath.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "invalid group fixture");
   add(tZip, "3D/3dmodel.model", tBad);
   check(zip_close(tZip) == 0, "invalid index fixture");
   bool tRejected = false;
   try
   {
      Project::load(tPath);
   }
   catch (const std::exception &)
   {
      tRejected = true;
   }
   check(tRejected, "accepted invalid material index");

   const QByteArray tCura = tStart + R"(<object id="3"><metadatagroup>
      <metadata name="cura:extruder_nr">1</metadata></metadatagroup>)" +
                            tMesh + tEnd;
   const QByteArray tStack = "[metadata]\nposition = 1\n[containers]\n4 = ocean\n";
   const QByteArray tMaterial = "<fdmmaterial><metadata><color_code>#123ABC</color_code></metadata></fdmmaterial>";
   for (int tI = 0; tI < 3; ++tI)
   {
      tZip = zip_open(tPath.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
      check(tZip, "Cura archive");
      add(tZip, "3D/3dmodel.model", tCura);
      add(tZip, "Cura/right.extruder.cfg", tStack);
      if (tI)
      {
         add(tZip, tI == 1 ? "Cura/ocean.fdm_material" : "Cura/ocean.xml.fdm_material", tMaterial);
      }
      check(zip_close(tZip) == 0, "Cura fixture");
      const Project tLoaded = Project::load(tPath);
      check(tLoaded.mFormat == Project::Cura && tLoaded.mUsed == QSet<int>{2} &&
                tLoaded.mScene.mFaces.first().mTool == 2 &&
                tLoaded.mColors.value(2) == (tI ? QColor("#123ABC") : QColor()),
            "Cura extruder and optional embedded material");
      check(tLoaded.previewColors().value(2).isValid() && tLoaded.mSuggestedColors.isEmpty() == bool(tI),
            "Cura suggestion must never replace an embedded color");
      tLoaded.save(tOut, Mapping{{2, 1}}, tRack);
      check(Project::load(tOut).mUsed == QSet<int>{1}, "Cura export");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Exercise sparse numeric metadata, painted faces above eight and tool reuse together.
 *
 * @details The two split children use tools 9 and 16. Nonconsecutive source IDs and high-numbered
 *    destinations expose assumptions about contiguous tool lists.
 *
 * @param aDir Temporary directory for the fixture.
 * @param aRack Physical palette for the test printer.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkManyTools(const QString &aDir, const Palette &aRack)
{
   const QString tFile = aDir + "/many.3mf";
   const QString tOut = aDir + "/many_mapped.3mf";
   zip_t *tZip = zip_open(tFile.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "multi-tool fixture");
   QByteArray tModel = R"(<model xmlns:slic3rpe="urn:prusa"><resources><object id="1"><mesh>
    <vertices><vertex x="0" y="0" z="0"/><vertex x="1" y="0" z="0"/>
    <vertex x="0" y="1" z="0"/></vertices><triangles>
    <triangle v1="0" v2="1" v3="2" slic3rpe:mmu_segmentation="DC6C1"/>
    <triangle v1="0" v2="1" v3="2"/></triangles></mesh></object></resources>
    <build><item objectid="1"/></build></model>)";
   // Use sparse IDs to catch accidental indexing by row number.
   QByteArray tParts = "<config><object id='1'><metadata key='extruder' value='150'/>";
   for (int tI = 1; tI <= 12; ++tI)
   {
      tParts += "<volume firstid='" + QByteArray::number(tI + 1) + "' lastid='" + QByteArray::number(tI + 1) +
                "'><metadata key='extruder' value='" + QByteArray::number(tI) + "'/></volume>";
   }
   tParts += "</object></config>";
   QByteArray tConfig = "; wipe_tower = 1\n; perimeter_extruder = 12\n; filament_colour = ";
   Palette tColors;
   for (int tI = 1; tI <= 16; ++tI)
   {
      if (tI > 1)
      {
         tConfig += ";";
      }
      tColors[tI] = aRack.value((tI - 1) % 8 + 1);
      tConfig += tColors.value(tI).name().toUtf8();
   }
   add(tZip, "3D/3dmodel.model", tModel);
   add(tZip, "Metadata/Slic3r_PE.config", tConfig);
   add(tZip, "Metadata/Slic3r_PE_model.config", tParts);
   check(zip_close(tZip) == 0, "multi-tool fixture close");
   const Project tProject = Project::load(tFile);
   check(tProject.mUsed.size() == 14 && tProject.mUsed.contains(150), "source IDs");
   check(tProject.mColors.size() == 16 && tProject.mColors.value(12).rgb() == tColors.value(12).rgb(),
         "source palette");
   check(tProject.mScene.mFaces.size() == 3 && tProject.mScene.mFaces.at(0).mTool == 9 &&
             tProject.mScene.mFaces.at(1).mTool == 16 && tProject.mScene.mFaces.at(2).mTool == 150,
         "source mesh");
   Palette tUsed;
   for (int tI : tProject.mUsed)
   {
      tUsed[tI] = tProject.mColors.value(tI);
   }
   tUsed[150] = aRack.value(6);
   Mapping tMap = Project::match(tUsed, aRack);
   check(tMap.size() == 14 && tMap.value(9) == 1 && tMap.value(16) == 8 && tMap.value(150) == 6 && tMap.value(12) == 4,
         "nearest shared tools");
   tMap[9] = 7;
   // Check save progress as well as the resulting tool assignments.
   SaveProbe tProgress;
   tProject.save(tOut, tMap, aRack, PartEdits(), &tProgress);
   check(tProgress.mLast == 99 && tProgress.mMapped && tProgress.mCompressed && tProgress.mVerified &&
             tProgress.mWritten,
         "missing save stage");
   Project tResult = Project::load(tOut);
   check(tResult.mColors.size() == 8 && tResult.mUsed.size() == 8, "output palette");
   for (int tI : tResult.mUsed)
   {
      check(tI >= 1 && tI <= 8, "invalid physical tool");
   }
   check(tResult.mScene.mFaces.size() == 3 && tResult.mScene.mFaces.at(0).mTool == 7 &&
             tResult.mScene.mFaces.at(1).mTool == 8 && tResult.mScene.mFaces.at(2).mTool == 6,
         "saved mesh");
   check(readEntry(tOut, "Metadata/Slic3r_PE.config").contains("perimeter_extruder = 4"), "feature assignment");
   for (int tStop : {20, 57, 70, 99})
   {
      SaveProbe tCancel;
      tCancel.mStopAt = tStop;
      bool tStopped = false;
      Mapping tChanged = tMap;
      tChanged[9] = 5;
      try
      {
         tProject.save(tOut, tChanged, aRack, PartEdits(), &tCancel);
      }
      catch (const SaveProbe::Stop &)
      {
         tStopped = true;
      }
      check(tStopped && Project::load(tOut).mDigest == tResult.mDigest, "canceled save replaced output");
   }
   Palette tWide = aRack;
   for (QColor &tColor : tWide)
   {
      tColor = QColor::fromRgb(tColor.rgb());
   }
   for (int tI = 9; tI <= Project::MaxTools; ++tI)
   {
      tWide[tI] = QColor::fromRgb(tI, 70, 140);
   }
   const Palette tPaintSource{{9, tWide.value(36)}, {150, tWide.value(35)}};
   const Mapping tLimited = Project::match(tPaintSource, tWide);
   check(tLimited.value(9) == 36 && tLimited.value(150) == 35, "paint-aware auto-match");
   Mapping tWideMap = tMap;
   tWideMap[150] = 36;
   tWideMap[9] = 18;
   const QString tWideFile = aDir + "/wide.3mf";
   tProject.save(tWideFile, tWideMap, tWide);
   const Project tWideResult = Project::load(tWideFile);
   check(tWideResult.mColors == tWide && tWideResult.mScene.mFaces.at(0).mTool == 18 &&
             tWideResult.mScene.mFaces.at(2).mTool == 36,
         "large rack and object tool");
   // Two virtual extruders beyond all 36 spools, including split paint and a gradient.
   const QJsonArray tMixes = QJsonDocument::fromJson(R"([
    {"kind":"fullspectrum","components":[{"extruder":1,"ratio":0.25},{"extruder":2,"ratio":0.75}]},
    {"kind":"gradient","minz":1,"maxz":20,"components":[{"extruder":3,"position":0},
      {"extruder":1,"position":0.3},{"extruder":36,"position":1}]}])")
                                 .array();
   check(tMixes.size() == 2 && ColorMix::valid(tMixes, 36) && !ColorMix::valid(tMixes, 35),
         "missing physical gradient component");
   const QString tMixed = aDir + "/mix.3mf";
   tProject.save(tMixed, tWideMap, tWide, PartEdits{{1, 37}, {2, 38}}, nullptr, tMixes);
   const Project tMixFile = Project::load(tMixed);
   check(tMixFile.mScene.mFaces.at(0).mTool == 37 && tMixFile.mScene.mFaces.at(1).mTool == 38 &&
             tMixFile.mColors.size() == 38 && tMixFile.mMixes.size() == 2,
         "ColorMix painted leaves");
   const QJsonObject tJson =
       QJsonDocument::fromJson(readEntry(tMixed, "Metadata/Prusa_Slicer_full_spectrum.json")).object();
   check(tJson.value("version").toInt() == 1 && tJson.value("physical_extruders").toArray().size() == 36 &&
             tJson.value("virtual_extruders").toArray().at(0).toObject().value("id").toInt() == 37 &&
             tMixFile.mMixes.at(1).toObject().value("minz").toInt() == 1 &&
             tMixFile.mMixes.at(1).toObject().value("components") == tMixes.at(1).toObject().value("components"),
         "FullSpectrum v1 metadata");
   check(readEntry(tMixed, "Metadata/Slic3r_PE.config").count('#') == 36, "physical spools only");
   const QByteArray tSettings = readEntry(tMixed, "Metadata/Slic3r_PE.config");
   const QByteArray tMatrixKey = "; wiping_volumes_matrix = ";
   check(tSettings.contains(tMatrixKey) &&
             tSettings.mid(tSettings.indexOf(tMatrixKey) + tMatrixKey.size()).split('\n').first().count(',') == 36 * 36 - 1,
         "virtual recipes must not add purge rows");
   check(Project::match(Palette{{1, tMixFile.mColors.value(37)}}, tMixFile.mColors).value(1) == 37,
         "auto-match virtual color");
   Mapping tIdentityMix;
   for (int tI : tMixFile.mUsed)
   {
      tIdentityMix[tI] = tI;
   }
   tMixFile.save(tWideFile, tIdentityMix, tWide, {}, nullptr, tMixFile.mMixes);
   check(Project::load(tWideFile).mMixes == tMixFile.mMixes, "replace existing recipes");
   tIdentityMix[37] = 1;
   tIdentityMix[38] = 2;
   tMixFile.save(tWideFile, tIdentityMix, tWide);
   check(Project::load(tWideFile).mMixes.isEmpty(), "remove unused ColorMix metadata");

   // Paint different leaves of the same split triangle independently.
   const PartEdits tOverrides{{1, 36}, {2, 17}};
   tProject.save(tWideFile, tWideMap, tWide, tOverrides);
   const QByteArray tPaintXml = readEntry(tWideFile, "3D/3dmodel.model");
   check(tPaintXml.contains("00EC13EC1") && tPaintXml.contains("MmPaintingVersion\">2<") &&
             tPaintXml.count("MmPaintingVersion") == 1,
         "version 2 split paint wire format");
   const Project tRepainted = Project::load(tWideFile);
   check(tRepainted.mScene.mFaces.at(0).mTool == 36 && tRepainted.mScene.mFaces.at(1).mTool == 17,
         "split leaf round trip");
   tRepainted.save(aDir + "/lower.3mf",
                   Mapping{{36, 3}, {17, 4}, {1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}, {6, 6}, {7, 7}, {8, 8}, {18, 2}},
                   aRack);
   const QByteArray tLowXml = readEntry(aDir + "/lower.3mf", "3D/3dmodel.model");
   check(tLowXml.contains("MmPaintingVersion\">1<") && tLowXml.contains("1C0C1"), "downgrade after low-tool remap");
   // PrinterCatalog emitted EC and FC without an extension byte. Make
   // sure the old split tree keeps both leaves when upgraded on save.
   tModel.replace("DC6C1", "FCEC1");
   const QString tLegacyPath = aDir + "/legacy.3mf";
   tZip = zip_open(tLegacyPath.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "legacy fixture");
   add(tZip, "3D/3dmodel.model", tModel);
   add(tZip, "Metadata/Slic3r_PE.config", tConfig);
   add(tZip, "Metadata/Slic3r_PE_model.config", tParts);
   check(zip_close(tZip) == 0, "legacy fixture close");
   const Project tLegacy = Project::load(tLegacyPath);
   check(tLegacy.mScene.mFaces.at(0).mTool == 17 && tLegacy.mScene.mFaces.at(1).mTool == 18, "legacy T17 and T18");
   Mapping tIdentity;
   for (int tI : tLegacy.mUsed)
   {
      tIdentity[tI] = tI <= 36 ? tI : 1;
   }
   tLegacy.save(tWideFile, tIdentity, tWide);
   check(readEntry(tWideFile, "3D/3dmodel.model").contains("01EC00EC1"), "upgrade legacy paint");

   tMap[150] = 9;
   bool tRejected = false;
   try
   {
      tProject.save(tOut, tMap, aRack);
   }
   catch (const std::exception &)
   {
      tRejected = true;
   }
   check(tRejected && Project::load(tOut).mDigest == tResult.mDigest, "out of range target");
}

//------------------------------------------------------------------------------
/**
 * @brief Simulate moving the JSON between independent installations.
 *
 * @details Simulate a second installation with an existing profile whose name conflicts with an
 *    incoming one.
 *
 * @param aDir Temporary directory for the fixture.
 * @param aSource Profiles to transfer to the independent store.
 * @param aDefaults Initial palette for missing spool entries.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkTransfer(const QString &aDir, const PrinterProfiles &aSource, const Palette &aDefaults)
{
   const QString tAll = aDir + "/all.json";
   const QString tOne = aDir + "/single.json";
   ProfileTransfer::write(tAll, aSource, true);
   ProfileTransfer::write(tOne, aSource, false);
   QFile tExport(tAll);
   check(tExport.open(QIODevice::ReadOnly), "open profile export");
   QJsonObject tLegacy = QJsonDocument::fromJson(tExport.readAll()).object();
   tExport.close();
   check(tLegacy.value("format").toString() == "3MFColorMixMapper.PrinterProfiles", "profile export identity");
   // Exercise the profile format identifier used before the application rename.
   tLegacy["format"] = "IndxMapper.PrinterProfiles";
   QFile tOldFile(aDir + "/legacy.json");
   check(tOldFile.open(QIODevice::WriteOnly), "create old export");
   tOldFile.write(QJsonDocument(tLegacy).toJson());
   tOldFile.close();
   PrinterProfiles tLocal;
   tLocal.mPrinters.append(PrinterProfile{"FAST", "custom", 2, aDefaults, QString()});
   const ProfileTransfer::Import tOneImport = ProfileTransfer::read(tOne, tLocal);
   check(tOneImport.mAdded == QStringList{"Fast (2)"} && tOneImport.mRenamed == 1 &&
             tOneImport.mProfiles.mPrinters.at(1).mTowerMode == WipeTowerMode::Disabled &&
             tOneImport.mProfiles.mPrinters.at(1).mTargetId == aSource.outputTarget() &&
             tOneImport.mProfiles.mPrinters.at(1).mFilaments == aSource.mPrinters.at(aSource.mActive).mFilaments,
         "single profile conflict");
   ProfileTransfer::Import tBatch = ProfileTransfer::read(tAll, tLocal);
   check(ProfileTransfer::read(tOldFile.fileName(), tLocal).mProfiles == tBatch.mProfiles,
         "import profiles from previous versions");
   check(tBatch.mAdded.size() == aSource.mPrinters.size() && tBatch.mProfiles.mActive == 0 &&
             tBatch.mProfiles.mPrinters.first() == tLocal.mPrinters.first(),
         "keep receiving profiles");
   check(tBatch.mProfiles.mPrinters.at(1) == aSource.mPrinters.first() &&
             tBatch.mProfiles.mPrinters.at(4) == aSource.mPrinters.at(3),
         "hidden colors and 36-slot rack");
   tBatch.mProfiles.mActive = tBatch.mPreferred;
   // Reopen the receiving store independently of the exported JSON.
   const QString tPath = aDir + "/destination.ini";
   {
      QSettings tStore(tPath, QSettings::IniFormat);
      check(tBatch.mProfiles.save(tStore), "persist imported profiles");
   }
   QSettings tStore(tPath, QSettings::IniFormat);
   PrinterProfiles tRestored;
   tRestored.load(tStore, aDefaults);
   check(tRestored == tBatch.mProfiles && tRestored.outputTarget() == aSource.outputTarget(),
         "restore transferred profile and nozzle");
   const ProfileTransfer::Import tRepeat = ProfileTransfer::read(tAll, tRestored);
   check(tRepeat.mAdded.isEmpty() && tRepeat.mSkipped == aSource.mPrinters.size() && tRepeat.mProfiles == tRestored,
         "idempotent import");

   QJsonObject tRoot = QJsonObject::fromVariantMap(aSource.toVariantMap());
   tRoot.insert("format", "3MFColorMixMapper.PrinterProfiles");
   tRoot.insert("version", 1);
   for (int tI = 0; tI < 6; ++tI)
   {
      QJsonObject tBad = tRoot;
      QJsonArray tItems = tRoot.value("printers").toArray();
      QJsonObject tLast = tItems.last().toObject();
      if (tI == 0)
      {
         tBad["version"] = 2;
      }
      if (tI == 1)
      {
         tLast["count"] = 37;
      }
      if (tI == 2)
      {
         tLast["targetId"] = "unknown machine";
      }
      if (tI == 3)
      {
         tLast["name"] = aSource.mPrinters.first().mName;
      }
      if (tI == 4)
      {
         QJsonArray tColors = tLast.value("colors").toArray();
         tColors[35] = "wrong";
         tLast["colors"] = tColors;
      }
      tItems[tItems.size() - 1] = tLast;
      tBad["printers"] = tItems;
      QFile tFile(tOne);
      check(tFile.open(QIODevice::WriteOnly), "bad transfer fixture");
      tFile.write(tI == 5 ? QByteArray("{bad") : QJsonDocument(tBad).toJson());
      tFile.close();
      bool tFailed = false;
      try
      {
         ProfileTransfer::read(tOne, tLocal);
      }
      catch (const std::runtime_error &)
      {
         tFailed = true;
      }
      check(tFailed && tLocal.mPrinters.size() == 1, "reject invalid transfer without partial application");
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Use an isolated file so this test never touches the user's profiles.
 *
 * @details Close the first settings object before loading a new collection from disk.
 *
 * @param aPath Input path for this case.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPrinterProfiles(const QString &aPath)
{
   Palette tDefaults;
   for (int tI = 1; tI <= Project::MaxTools; ++tI)
   {
      tDefaults[tI] = QColor::fromRgb(tI, 10, 20);
   }
   PrinterProfiles tProfiles;
   {
      QSettings tStore(aPath, QSettings::IniFormat);
      tStore.setValue("printer/toolCount", 5);
      tStore.setValue("printer_tool_2", "#123456");
      tStore.setValue("printer_tool_8", "#998877");
      tProfiles.load(tStore, tDefaults);
      check(tProfiles.mPrinters.size() == 1 && tProfiles.mPrinters.at(0).rack().size() == 5 &&
                tProfiles.mPrinters.at(0).mColors.value(2) == QColor("#123456"),
            "single-rack migration");
      tProfiles.mPrinters[0].mName = "Bench / MK4S";
      tProfiles.mPrinters[0].mPreset = "mmu3";
      check(tProfiles.contains("bench / mk4s"), "duplicate printer names");
      tProfiles.mPrinters.append(PrinterProfile{"Second printer", "ams1", 4, tDefaults, QString()});
      tProfiles.mPrinters.append(PrinterProfile{"H3C", "h3c9", 9, tDefaults, QString()});
      tProfiles.mPrinters.append(PrinterProfile{"Expanded", "atom_36", 36, tDefaults, QString()});
      check(tProfiles.outputTarget().isEmpty(), "legacy profile must keep original");
      tProfiles.mPrinters[0].mTargetId = "Original Prusa MK4S MMU3 0.4 nozzle";
      tProfiles.mPrinters.append(PrinterProfile{"Fine", "indx8", 8, tDefaults, "Prusa CORE One INDX 8T HF0.4 nozzle"});
      tProfiles.mPrinters.append(PrinterProfile{"Fast", "indx8", 8, tDefaults, "Prusa CORE One INDX 8T HF0.6 nozzle"});
      tProfiles.mPrinters[4].mTowerMode = WipeTowerMode::Enabled;
      tProfiles.mPrinters[5].mTowerMode = WipeTowerMode::Disabled;
      tProfiles.mPrinters[5].mFilaments["1"] =
          QJsonObject{{"brand", "Example"}, {"name", "Cyan"}, {"td", 2.5}, {"eligible", false}};
      tProfiles.mPrinters[0].mFilaments["36"] = QJsonObject{{"material", "PLA"}, {"finish", "Silk"}};
      tProfiles.mActive = 5;
      check(tProfiles.save(tStore), "save profiles");
   }
   QSettings tStore(aPath, QSettings::IniFormat);
   PrinterProfiles tLoaded;
   tLoaded.load(tStore, tDefaults);
   check(tLoaded == tProfiles && tLoaded.mPrinters.at(0).mColors.value(8) == QColor("#998877"),
         "profile round trip with hidden colors");
   checkTransfer(QFileInfo(aPath).absolutePath(), tLoaded, tDefaults);
   check(tLoaded.outputTarget() == "Prusa CORE One INDX 8T HF0.6 nozzle", "restore active nozzle");
   tLoaded.mActive = 4;
   check(tLoaded.outputTarget() == "Prusa CORE One INDX 8T HF0.4 nozzle", "independent nozzle");
   tLoaded.mPrinters[4].mTargetId.clear();
   check(tLoaded.save(tStore), "save keep original");
   tLoaded.load(tStore, tDefaults);
   check(tLoaded.outputTarget().isEmpty() && tLoaded.mPrinters.at(5).mTargetId == tProfiles.outputTarget(),
         "clear only the active printer");
   QVariantMap tData = tStore.value("printer/profilesV1").toMap();
   QVariantList tEntries = tData.value("printers").toList();
   QVariantMap tOld = tEntries.at(0).toMap();
   tOld.remove("targetId");
   tEntries[0] = tOld;
   QVariantMap tMismatch = tEntries.at(1).toMap();
   // Simulate a target whose nozzle count no longer matches its saved rack.
   tMismatch["targetId"] = tProfiles.outputTarget();
   tEntries[1] = tMismatch;
   QVariantMap tUnknown = tEntries.at(5).toMap();
   tUnknown["targetId"] = "Retired printer";
   tEntries[5] = tUnknown;
   tData["printers"] = tEntries;
   tStore.setValue("printer/profilesV1", tData);
   tLoaded.load(tStore, tDefaults);
   check(tLoaded.mPrinters.at(0).mTargetId.isEmpty() && tLoaded.mPrinters.at(1).mTargetId.isEmpty() &&
             tLoaded.mPrinters.at(5).mTargetId.isEmpty() &&
             tLoaded.mPrinters.at(0).mColors.value(2) == QColor("#123456"),
         "old, incompatible and unknown targets safely keep original");
   QSet<QString> tKeys;
   for (const PrinterPreset &tPreset : printerPresets())
   {
      check(!tKeys.contains(tPreset.mKey) && tPreset.mCount >= 0 && tPreset.mCount <= Project::MaxTools,
            "invalid printer preset");
      tKeys.insert(tPreset.mKey);
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Studio fixture with an external component, another member using the same local ID, nested
 *    transform, part override and split triangle.
 *
 * @details The test includes a component in a separate model member so relative paths affect the
 *    result.
 *
 * @param aDir Temporary directory for the fixture.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkStudioImport(const QString &aDir)
{
   const QByteArray tMesh = R"(<model><resources><object id="2"><mesh>
    <vertices><vertex x="0" y="0" z="0"/><vertex x="1" y="0" z="0"/>
    <vertex x="0" y="1" z="0"/></vertices><triangles>
    <triangle v1="0" v2="1" v3="2" paint_color="841"/>
    <triangle v1="0" v2="1" v3="2"/></triangles></mesh></object></resources></model>)";
   const QByteArray tRoot = R"(<model xmlns:p="http://schemas.microsoft.com/3dmanufacturing/production/2015/06">
    <metadata name="Application">BambuStudio</metadata><resources>
    <object id="1"><components><component objectid="2" p:path="/3D/Objects/a.model"
    transform="1 0 0 0 1 0 0 0 1 5 0 0"/><component objectid="3"/></components></object>
    <object id="3"><components><component objectid="2" p:path="Objects/b.model"/></components></object>
    </resources><build><item objectid="1" transform="1 0 0 0 1 0 0 0 1 10 2 3"/>
    <item objectid="1"/></build></model>)";
   const QByteArray tSettings = R"({"filament_colour":["#112233FF","#993300","#AABBCC"],
    "machine_start_gcode":"do not transfer"})";
   const QByteArray tConfig = R"(<config><object id="1"><metadata key="name" value="Test &amp; part"/>
    <metadata key="extruder" value="1"/><part id="2" subtype="normal_part">
    <metadata key="extruder" value="3"/></part></object></config>)";
   const QString tIn = aDir + "/Studio.3mf";
   const QString tOut = aDir + "/Converted.3mf";
   zip_t *tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "Studio archive");
   add(tZip, "3D/3dmodel.model", tRoot);
   // Keep component definitions in separate members to test path resolution.
   add(tZip, "3D/Objects/a.model", tMesh);
   add(tZip, "3D/Objects/b.model", tMesh);
   add(tZip, "Metadata/model_settings.config", tConfig);
   add(tZip, "Metadata/project_settings.config", tSettings);
   check(zip_close(tZip) == 0, "Studio archive creation");
   Project tProject = Project::load(tIn);
   check(tProject.isStudio() && tProject.mColors.value(1) == QColor("#112233") &&
             tProject.mUsed == QSet<int>({1, 2, 3}),
         "Studio colors");
   const QVector<Face> &tFaces = tProject.mScene.mFaces;
   check(tFaces.size() == 12 && tFaces.at(2).mA == QVector3D(15, 2, 3) && tFaces.at(8).mA == QVector3D(5, 0, 0) &&
             tFaces.at(2).mTool == 3 && tFaces.at(1).mTool == 2 && tFaces.at(0).mTool == 1,
         "Studio instance or split paint");
   Palette tRack = {{1, QColor("#993300")}, {2, QColor("#112233")}};
   Mapping tMap = Project::match(tProject.mColors, tRack);
   tMap[3] = 2;
   PartEdits tEdits;
   tEdits[tFaces.at(2).mLeaf] = 1;
   tProject.mOutputTarget = "Original Prusa XL - 2T Input Shaper 0.4 nozzle";
   tProject.save(tOut, tMap, tRack, tEdits);
   // Inspect the reopened archive independently of the importer's intermediate scene.
   Project tSaved = Project::load(tOut);
   check(tSaved.mPrinterModel == "XL2IS" && tSaved.mPrinterId == tProject.mOutputTarget, "Studio printer target");
   check(!tSaved.isStudio() && tSaved.mColors == tRack && tSaved.mScene.mFaces.at(2).mTool == 1 &&
             tSaved.mScene.mFaces.at(8).mTool == 2 && tSaved.mScene.mFaces.at(0).mTool == 2,
         "Converted profile, reused component or part override");
   const QByteArray tXml = readEntry(tOut, "3D/3dmodel.model");
   QDomDocument tDoc;
   check(tDoc.setContent(tXml) && tXml.contains("slic3rpe:mmu_segmentation") && !tXml.contains("paint_color") &&
             !tXml.contains("p:path"),
         "Prusa model XML");
   check(!readEntry(tOut, "Metadata/Slic3r_PE.config").contains("machine_start_gcode"),
         "Studio commands leaked into output");

   // Orca also writes standalone objects with a part ID independent of the mesh ID.
   QByteArray tInline = tMesh;
   tInline.replace("<resources>", "<metadata name='Application'>OrcaSlicer</metadata><resources>");
   tInline.replace("</model>", "<build><item objectid='2'/></build></model>");
   QByteArray tInlineConfig = tConfig;
   tInlineConfig.replace("object id=\"1\"", "object id=\"2\"");
   tInlineConfig.replace("part id=\"2\"", "part id=\"1\"");
   tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "Orca archive");
   add(tZip, "3D/3dmodel.model", tInline);
   add(tZip, "Metadata/model_settings.config", tInlineConfig);
   add(tZip, "Metadata/project_settings.config", tSettings);
   check(zip_close(tZip) == 0, "Orca archive creation");
   tProject = Project::load(tIn);
   check(tProject.mScene.mFaces.size() == 3 && tProject.mScene.mFaces.at(2).mTool == 3, "Orca volume");
   tProject.save(tOut, tMap, tRack);
   check(Project::load(tOut).mScene.mFaces.at(2).mTool == 2, "Orca remap");
   // OrcaBadge has assignments but an empty project_settings.config object.
   const QByteArray tEmpty = "{}";
   tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "Orca missing palette archive");
   add(tZip, "3D/3dmodel.model", tInline);
   add(tZip, "Metadata/model_settings.config", tInlineConfig);
   add(tZip, "Metadata/project_settings.config", tEmpty);
   check(zip_close(tZip) == 0, "Orca missing palette fixture");
   const Project tBlank = Project::load(tIn);
   const Palette tPreview = tBlank.previewColors();
   check(tBlank.mColors.isEmpty() && tPreview.size() == 3 && tPreview.value(1).isValid() &&
             tPreview.value(1) != tPreview.value(2) && tPreview == Project::load(tIn).previewColors(),
         "distinct stable preview colors");
   tInline.replace("841", "6FCEC1"); // Studio T17, T24.
   tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "high Studio archive");
   add(tZip, "3D/3dmodel.model", tInline);
   add(tZip, "Metadata/model_settings.config", tInlineConfig);
   add(tZip, "Metadata/project_settings.config", tSettings);
   check(zip_close(tZip) == 0, "high Studio archive close");
   tProject = Project::load(tIn);
   check(tProject.mScene.mFaces.at(0).mTool == 17 && tProject.mScene.mFaces.at(1).mTool == 24, "Studio extended paint");
   for (int tI = 3; tI <= 36; ++tI)
   {
      tRack[tI] = QColor::fromRgb(tI, 100, 150);
   }
   tMap[17] = 19;
   tMap[24] = 35;
   tProject.save(tOut, tMap, tRack, PartEdits{{3, 36}});
   tSaved = Project::load(tOut);
   check(tSaved.mScene.mFaces.at(0).mTool == 19 && tSaved.mScene.mFaces.at(1).mTool == 35 &&
             tSaved.mScene.mFaces.at(2).mTool == 36,
         "Studio high tool export");
   const QJsonArray tRecipe = QJsonDocument::fromJson(R"([{"kind":"fullspectrum","components":[
      {"extruder":1,"ratio":0.2},{"extruder":2,"ratio":0.3},{"extruder":36,"ratio":0.5}]}])")
                                  .array();
   tProject.save(tOut, tMap, tRack, PartEdits{{3, 37}}, nullptr, tRecipe);
   tSaved = Project::load(tOut);
   check(tSaved.mScene.mFaces.at(2).mTool == 37 && tSaved.mMixes.size() == 1, "Studio ColorMix export");
   tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
   check(tZip, "broken fixture");
   add(tZip, "3D/3dmodel.model", tRoot);
   add(tZip, "Metadata/project_settings.config", tSettings);
   check(zip_close(tZip) == 0, "broken fixture close");
   bool tRejected = false;
   try
   {
      Project::load(tIn);
   }
   catch (const std::exception &)
   {
      tRejected = true;
   }
   check(tRejected, "accepted missing Studio component");
}

//------------------------------------------------------------------------------
/**
 * @brief Sparse plate IDs, an empty plate, two instances of the same object and a third object used on
 *    only one plate.
 *
 * @details The build order interleaves IDs. A plate ID is an archive identifier and need not match the
 *    position in the list.
 *
 * @param aDir Temporary directory for the fixture.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void checkPlates(const QString &aDir)
{
   // Build a plate fixture with separate component files and repeated instances.
   const QByteArray tRoot = R"(<model xmlns:p="urn:production"><resources>
    <object id="10"><components><component objectid="1" p:path="/3D/Objects/a.model"/></components></object>
    <object id="20"><components><component objectid="1" p:path="/3D/Objects/b.model"/></components></object>
    </resources><build>
    <item objectid="10" transform="1 0 0 0 1 0 0 0 1 20 30 0"/>
    <item objectid="20" transform="1 0 0 0 1 0 0 0 1 400 50 0"/>
    <item objectid="10" transform="0 1 0 -1 0 0 0 0 1 440 60 2"/>
    </build></model>)";
   const QByteArray tMesh = R"(<model><resources><object id="1"><mesh>
    <vertices><vertex x="0" y="0" z="0"/><vertex x="2" y="0" z="0"/>
    <vertex x="0" y="1" z="0"/></vertices><triangles>
    <triangle v1="0" v2="1" v3="2"/></triangles></mesh></object></resources></model>)";
   const QByteArray tConfig = R"(<config>
    <object id="10"><metadata key="extruder" value="1"/></object>
    <object id="20"><metadata key="extruder" value="2"/></object>
    <plate><metadata key="plater_id" value="1"/><model_instance>
        <metadata key="object_id" value="10"/><metadata key="instance_id" value="0"/>
    </model_instance></plate>
    <plate><metadata key="plater_id" value="2"/></plate>
    <plate><metadata key="plater_id" value="4"/><metadata key="plater_name" value="Pair"/>
      <metadata key="thumbnail_file" value="/Metadata/Pair.png"/>
      <model_instance><metadata key="object_id" value="10"/><metadata key="instance_id" value="1"/></model_instance>
      <model_instance><metadata key="object_id" value="20"/><metadata key="instance_id" value="0"/></model_instance>
    </plate></config>)";
   const QByteArray tSettings = R"({"filament_colour":["#112233","#FF6688"],
       "printable_area":["0x0","200x0","200x200","0x200"]})";
   const QString tPath = aDir + "/plates.3mf";
   // Exercise a complete archive, a missing component and duplicate plate membership.
   for (int tPass = 0; tPass < 3; ++tPass)
   {
      zip_t *tZip = zip_open(tPath.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
      check(tZip, "plates fixture");
      QByteArray tParts = tConfig;
      if (tPass == 2)
      {
         tParts.replace("instance_id\" value=\"1", "instance_id\" value=\"0");
      }
      add(tZip, "3D/3dmodel.model", tRoot);
      add(tZip, "3D/Objects/a.model", tMesh);
      if (tPass != 1)
      {
         add(tZip, "3D/Objects/b.model", tMesh);
      }
      add(tZip, "Metadata/model_settings.config", tParts);
      add(tZip, "Metadata/project_settings.config", tSettings);
      check(zip_close(tZip) == 0, "write plates");
      // Listing plates and opening the first plate should not require the second mesh.
      if (tPass < 2)
      {
         Project tList = Project::load(tPath, nullptr, -1);
         check(tList.needsPlate() && tList.mPlates.size() == 2 && !tList.mPlates.contains(2) &&
                   tList.mPlates.value(4).contains("Pair") && tList.mScene.mFaces.isEmpty(),
               "plate picker");
         check(tList.mPlateCounts.value(4) == 2 && tList.mPlateNames.value(4) == "Pair" &&
                   tList.mPlateImages.value(4).value(0) == "metadata/pair.png" &&
                   tList.mPlateImages.value(4).contains("metadata/plate_4_small.png") &&
                   !tList.mPlateImages.contains(2),
               "thumbnail paths use occupied plate IDs");
         Project tFirst = Project::load(tPath, nullptr, 1);
         check(tFirst.mUsed == QSet<int>({1}) && tFirst.mScene.mFaces.size() == 1 &&
                   tFirst.mScene.mFaces.first().mA == QVector3D(20, 30, 0),
               "first plate isolation");
      }
      if (tPass)
      {
         bool tRejected = false;
         try
         {
            Project::load(tPath, nullptr, 4);
         }
         catch (const std::exception &)
         {
            tRejected = true;
         }
         check(tRejected, "missing component or duplicate membership was accepted");
         continue;
      }
      // Inspect the combined plate only after the malformed variants have been rejected.
      Project tSelected = Project::load(tPath, nullptr, 4);
      check(tSelected.suggestedName().endsWith("plates_plate4_mapped.3mf"), "plate filename");
      const QVector<Face> &tFaces = tSelected.mScene.mFaces;
      check(tFaces.size() == 2 && tFaces[0].mTool == 2 && tFaces[1].mTool == 1 &&
                tFaces[1].mA - tFaces[0].mA == QVector3D(40, 10, 2) &&
                tFaces[1].mB - tFaces[1].mA == QVector3D(0, 2, 0) && tFaces[0].mA.x() > 0 && tFaces[1].mA.x() < 200,
            "instance placement");
      const Palette tRack = {{1, Qt::red}, {2, Qt::blue}};
      tSelected.save(tSelected.suggestedName(), Mapping{{1, 2}, {2, 1}}, tRack);
      Project tOutput = Project::load(tSelected.suggestedName());
      check(!tOutput.isStudio() && tOutput.mPlates.isEmpty() && tOutput.mScene.mFaces.size() == 2 &&
                tOutput.mScene.mFaces[0].mTool == 1 && tOutput.mScene.mFaces[1].mTool == 2,
            "plate round trip");
      tSelected.save(tSelected.suggestedName(), Mapping{{1, 2}, {2, 1}}, tRack, PartEdits{{2, 1}});
      check(Project::load(tSelected.suggestedName()).mScene.mFaces[1].mTool == 1, "plate part edit");
   }
}
} // namespace
} // namespace ColorMapper

//------------------------------------------------------------------------------
/**
 * @brief Run the fixture checks and report the first failure.
 *
 * @details Use a temporary directory to isolate all output and preference changes in this run.
 *
 * @param None.
 *
 * @return Zero on success.
 */
//------------------------------------------------------------------------------
int main()
{
   using namespace ColorMapper;
   try
   {
      // Keep temporary files scoped to this operation so failures also clean them up.
      QTemporaryDir tDir;
      checkBedExport(tDir.path());
      checkPrinterProfiles(tDir.filePath("profiles.ini"));
      QString tFile = tDir.filePath("two.parts.3mf");
      create(tFile, "841");
      Project tProject = Project::load(tFile);
      check(tProject.mUsed == QSet<int>({1, 2, 3, 8}), "tool discovery");
      check(tProject.mPaintTools == QSet<int>({1, 2, 8}), "metadata-only paint discovery");
      check(tProject.mColors.value(2) == QColor(Qt::green), "read colors");
      Palette tRack;
      for (int tI = 1; tI <= 8; ++tI)
      {
         tRack[tI] = QColor::fromHsv((tI - 1) * 45, 255, 255).toRgb();
      }
      const QString tRetargeted = tDir.filePath("target.3mf");
      const QJsonObject tCatalog = PrinterTarget::catalog();
      check(!tCatalog.isEmpty(), "missing target catalog");
      for (const QString &tName : tCatalog.keys())
      {
         check(!QImage(PrinterTarget::image(tName)).isNull(), "missing printer image");
         Project tCopy = tProject;
         tCopy.mOutputTarget = tName;
         const int tCount = PrinterTarget::count(tName);
         check(tCount > 0 && tCount <= 8, "unexpected physical slot count");
         Palette tTools;
         for (int tI = 1; tI <= tCount; ++tI)
         {
            tTools[tI] = QColor(tRack.value(tI).name());
         }
         Mapping tAssignments;
         for (int tI : tCopy.mUsed)
         {
            tAssignments[tI] = qMin(tI, tCount);
         }
         tCopy.save(tRetargeted, tAssignments, tTools);
         const Project tRead = Project::load(tRetargeted);
         check(tRead.mPrinterId == tName && !tRead.mPrinterModel.isEmpty() && !tRead.mPrinterVariant.isEmpty() &&
                   tRead.mExtruderColors == tTools && tRead.mFilamentColors == tTools,
               "printer or palette round trip");
      }
      const QString tIndx = "Prusa CORE One INDX 8T HF0.4 nozzle";
      const QByteArray tNew =
          PrinterTarget::apply("; printer_model = OLD\n; start_gcode = OLD\n"
                               "; printer_settings_id = OLD\n; printer_variant = OLD\n; layer_height = 0.13\n",
                               tIndx, tRack);
      check(!tNew.contains("= OLD") && tNew.contains("printer_model = COREONE_INDX8T") &&
                tNew.contains("printer_variant = HF0.4") && tNew.contains("layer_height = 0.13"),
            "stale printer settings or missing print settings");
      check(PrinterTarget::apply(tNew, QString(), tRack) == tNew, "keep original");
      bool tFailed = false;
      try
      {
         PrinterTarget::apply(tNew, tIndx, Palette{{1, Qt::red}});
      }
      catch (const std::runtime_error &)
      {
         tFailed = true;
      }
      check(tFailed, "incompatible printer tool count accepted");
      checkPrusaColors(tDir.path());
      checkStudioImport(tDir.path());
      checkPlates(tDir.path());
      checkOtherFormats(tDir.path());
      checkManyTools(tDir.path(), tRack);
      for (int tCount = 1; tCount <= Project::MaxTools; ++tCount)
      {
         Palette tPhysical, tInputs;
         for (int tI = 1; tI <= tCount; ++tI)
         {
            tPhysical[tI] = QColor::fromRgb(QColor::fromHsv((tI * 9) % 360, 200, 240).rgb());
         }
         for (int tI = 1; tI <= tCount; ++tI)
         {
            tInputs[tI] = tPhysical.value(tCount + 1 - tI);
         }
         Mapping tReverse = Project::match(tInputs, tPhysical);
         for (int tI = 1; tI <= tCount; ++tI)
         {
            check(tReverse.value(tI) == tCount + 1 - tI, "variable rack matching");
         }
         tInputs[150] = tPhysical.value(tCount);
         check(Project::match(tInputs, tPhysical).value(150) == tCount, "variable shared match");

         Mapping tShared;
         for (int tI : tProject.mUsed)
         {
            tShared[tI] = tCount;
         }
         const QString tPath = tDir.filePath(QString("rack%1.3mf").arg(tCount));
         tProject.save(tPath, tShared, tPhysical);
         Project tSaved = Project::load(tPath);
         check(tSaved.mUsed == QSet<int>({tCount}) && tSaved.mColors == tPhysical, "rack export");
         tShared[1] = tCount + 1;
         bool tInvalid = false;
         try
         {
            tProject.save(tPath, tShared, tPhysical);
         }
         catch (const std::exception &)
         {
            tInvalid = true;
         }
         check(tInvalid, "inactive destination accepted");
      }
      Mapping tMap = {{1, 8}, {2, 1}, {3, 6}, {8, 2}};
      QString tOut = tProject.suggestedName();
      check(tOut.endsWith("two.parts_mapped.3mf"), "output name");
      tProject.save(tOut, tMap, tRack);
      QByteArray tModel = readEntry(tOut, "3D/3dmodel.model");
      check(tModel.contains("mmu_segmentation=\"45C1\"") && tModel.contains("mmu_segmentation=\"8\"") &&
                tModel.contains("xmlns:slic3rpe="),
            "split or whole paint");
      check(readEntry(tOut, "Metadata/asset.bin") == "unchanged", "asset");
      check(readEntry(tOut, "Metadata/Slic3r_PE.config").contains("perimeter_extruder = 8"), "feature override");
      QDomDocument tDom;
      check(bool(tDom.setContent(readEntry(tOut, "Metadata/Slic3r_PE_model.config"))), "XML");
      QDomNodeList tList = tDom.elementsByTagName("metadata");
      check(tList.at(0).toElement().attribute("value") == "6" && tList.at(1).toElement().attribute("value") == "1" &&
                tList.at(2).toElement().attribute("value") == "0",
            "parts");
      check(Project::load(tOut).mColors.size() == 8, "palette");
      check(Project::load(tFile).mDigest == tProject.mDigest, "original changed");
      bool tRejected = false;
      try
      {
         tProject.save(tFile, tMap, tRack);
      }
      catch (const std::exception &)
      {
         tRejected = true;
      }
      check(tRejected, "overwrite");
      for (int tI : tMap.keys())
      {
         tMap[tI] = 5;
      }
      tProject.save(tOut, tMap, tRack);
      check(Project::load(tOut).mUsed == QSet<int>({5}), "manual merge");
      Palette tSource;
      for (int tI = 1; tI <= 8; ++tI)
      {
         tSource[tI] = tRack[9 - tI];
      }
      Mapping tMatch = Project::match(tSource, tRack);
      for (int tI = 1; tI <= 8; ++tI)
      {
         check(tMatch.value(tI) == 9 - tI, "eight-way matching");
      }
      tSource[1] = tSource[2];
      tMatch = Project::match(tSource, tRack);
      check(tMatch[1] != tMatch[2], "duplicate match");
      for (QByteArray tBad : {QByteArray("C"), QByteArray("41"), QByteArray("Z"), QByteArray("EC"), QByteArray("0EC"),
                              QByteArray("FFEC")})
      {
         create(tFile, tBad, true);
         tRejected = false;
         try
         {
            Project::load(tFile);
         }
         catch (const std::exception &)
         {
            tRejected = true;
         }
         check(tRejected, "bad paint");
      }
   }
   catch (const std::exception &tE)
   {
      std::cerr << tE.what() << std::endl;
      return 1;
   }
   return 0;
}

// UNCLASSIFIED

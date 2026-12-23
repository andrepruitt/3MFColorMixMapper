#include "ColorMix.h"
#include "Project.h"
#include "PrinterProfiles.h"
#include "ProfileTransfer.h"
#include <QFileInfo>
#include "PrinterTarget.h"
#include <QImage>
#include <QDomDocument>
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
#include <zip.h>
namespace
{
void check(bool aTest, const char *aMessage)
{
  if (!aTest)
    throw std::runtime_error(aMessage);
}
/** Exercise cancellation just before commit, including existing output. */
class SaveProbe : public LoadProgress
{
public:
  struct Stop
  {
  };
  int last = -1;
  int stopAt = 100;
  bool mapped = false, compressed = false, verified = false, written = false;
  void report(int aPercent, const QString &aStage) override
  {
    check(aPercent >= last && aPercent < 100 && !aStage.isEmpty(), "invalid save progress");
    last = aPercent;
    mapped |= aStage.startsWith("Remapping");
    compressed |= aStage.startsWith("Compressing");
    verified |= aStage.startsWith("Verifying");
    written |= aStage.startsWith("Writing");
    if (last >= stopAt)
      throw Stop();
  }
};

void add(zip_t *aZip, const char *aName, const QByteArray &aValue)
{
  zip_source_t *tSource = zip_source_buffer(aZip, aValue.constData(), aValue.size(), 0);
  check(tSource && zip_file_add(aZip, aName, tSource, 0) >= 0, "fixture write");
}
void create(const QString &aFile, QByteArray aPaint, bool aExtended = false)
{
  zip_t *tZip = zip_open(aFile.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
  check(tZip, "fixture creation");
  QByteArray tModel = "<model xmlns=\"urn:example\" xmlns:slic3rpe=\"urn:prusa\"><triangle "
                      "v1=\"1\" slic3rpe:mmu_segmentation=\"" +
                      aPaint + "\"/><triangle slic3rpe:mmu_segmentation=\"5C\"/></model>";
  if (aExtended)
    tModel.replace("<triangle v1=", "<metadata name='slic3rpe:MmPaintingVersion'>2</metadata><triangle v1=");
  QByteArray tConfig = "; filament_colour = #FF0000;#00FF00;#0000FF\n; perimeter_extruder = 1\n; "
                       "layer_height = 0.2\n";
  QByteArray tParts =
      "<config><object><metadata value='3' type='object' key='extruder'/><volume><metadata "
      "key='extruder' type='volume' value='2'/><metadata key='extruder' type='volume' "
      "value='0'/></volume></object></config>";
  QByteArray tAsset = "unchanged";
  add(tZip, "3D/3dmodel.model", tModel);
  add(tZip, "Metadata/Slic3r_PE_model.config", tParts);
  add(tZip, "Metadata/Slic3r_PE.config", tConfig);
  add(tZip, "Metadata/asset.bin", tAsset);
  check(zip_close(tZip) == 0, "fixture close");
}
QByteArray readEntry(const QString &aFile, const char *aName)
{
  zip_t *tZip = zip_open(aFile.toUtf8(), ZIP_RDONLY, nullptr);
  check(tZip, "reopen");
  zip_file_t *tIn = zip_fopen(tZip, aName, 0);
  check(tIn, "missing member");
  QByteArray tResult(4096, 0);
  int tSize = zip_fread(tIn, tResult.data(), 4096);
  check(tSize > 0, "empty member");
  tResult.resize(tSize);
  zip_fclose(tIn);
  zip_discard(tZip);
  return tResult;
}
/** Exercise all three Prusa records in a single archive. Unpainted children
 * inherit the part tool, and an explicit paint leaf overrides the part. */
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
  for (int i = 0; i < 2; ++i)
  {
    const QByteArray tConfig = (i ? tExtruders+tFilaments : tFilaments+tExtruders)
                              + "; perimeter_extruder = 5\r\n";
    zip_t *tZip = zip_open(tFile.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
    check(tZip,"palette fixture");
    add(tZip,"3D/3dmodel.model",tMesh);
    add(tZip,"Metadata/Slic3r_PE_model.config",tParts);
    add(tZip,"Metadata/Slic3r_PE.config",tConfig);
    check(zip_close(tZip)==0,"palette fixture close");
    const Project tProject = Project::load(tFile);
    check(tProject.extruderColors.value(1)==QColor("#FF8000") &&
          tProject.filamentColors.value(1)==QColor("#111111"),"preserve both file palettes");
    check(tProject.colors == Palette{{1,QColor("#FF8000")},{2,QColor("#DB5182")},
          {3,QColor("#3BC0EB")},{4,QColor("#9900FF")},{5,QColor("#223344")},
          {6,QColor("#9900FF")}},"per-slot color priority and gaps");
    check(tProject.objectTools==QSet<int>{1} && tProject.volumeTools==QSet<int>{2} &&
          tProject.paintTools==QSet<int>({3,4}) && tProject.featureTools==QSet<int>{5} &&
          tProject.used==QSet<int>({1,2,3,4,5}),"Prusa assignment sources and unused color");
    const QVector<Face> &tFaces = tProject.scene.faces;
    check(tFaces.size()==5 && tFaces.at(0).tool==1 && tFaces.at(1).tool==2 &&
          tFaces.at(2).tool==3 && tFaces.at(3).tool==2 && tFaces.at(4).tool==4,
          "object, part, paint and split inheritance");
    const Palette tRack{{1,QColor("#FF8000")},{2,QColor("#DB5182")}};
    const QString tOutput = aDir + "/palette_mapped.3mf";
    tProject.save(tOutput,Mapping{{1,2},{2,1},{3,2},{4,1},{5,1}},tRack);
    const Project tSaved = Project::load(tOutput);
    check(tSaved.extruderColors==tRack && tSaved.filamentColors==tRack &&
          tSaved.scene.faces.at(0).tool==2 && tSaved.scene.faces.at(1).tool==1 &&
          tSaved.scene.faces.at(2).tool==2,"round-trip Prusa palettes and assignments");
  }
}

/** Standard property tables use local zero-based indices. Cura positions
 * are zero-based too, but can be present without any embedded colors. */
void checkOtherFormats(const QString &aDir)
{
  const QString tPath = aDir + "/materials.3mf";
  const QString tOut = aDir + "/converted-colors.3mf";
  const QByteArray tStart = R"(<model xmlns:c="urn:materials" xmlns:cura="http://software.ultimaker.com/xml/cura/3mf/2015/10"><resources>)";
  const QByteArray tMesh = R"(<mesh><vertices><vertex x="0" y="0" z="0"/>
    <vertex x="1" y="0" z="0"/><vertex x="0" y="1" z="0"/></vertices>
    <triangles><triangle v1="0" v2="1" v3="2"/>)";
  const QByteArray tEnd = R"(</triangles></mesh></object></resources><build><item objectid="3"/></build></model>)";
  const QByteArray tModel = tStart + R"(<basematerials id="9"><base displaycolor="#FFFFFF"/>
      <base displaycolor="#102030FF"/></basematerials><c:colorgroup id="7">
      <c:color color="#334455"/><c:color color="#667788"/></c:colorgroup>
      <object id="3" pid="9" pindex="1">)" + tMesh +
      R"(<triangle v1="0" v2="1" v3="2" pid="7" pindex="0"/>
         <triangle v1="0" v2="1" v3="2" pid="7" p1="1" p2="0" p3="1"/>)" + tEnd;
  zip_t *tZip = zip_open(tPath.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
  check(tZip,"standard archive");
  add(tZip,"3D/3dmodel.model",tModel);
  check(zip_close(tZip)==0,"standard fixture");
  const Project tProject = Project::load(tPath);
  const QVector<Face> &tFaces = tProject.scene.faces;
  check(tProject.format==Project::Standard && tProject.vertexColors &&
        tProject.colors.value(2)==QColor("#102030") && tProject.colors.value(3)==QColor("#334455") &&
        tProject.used==QSet<int>({2,3,4}),"material group IDs and indices");
  check(tFaces.size()==6 && tFaces.at(0).tool==2 && tFaces.at(1).tool==3 &&
        tFaces.at(2).tool==4 && tFaces.at(3).tool==4 && tFaces.at(4).tool==3 &&
        tFaces.at(5).tool==4,"standard corner paint");
  const Palette tRack{{1,QColor("#FF0000")},{2,QColor("#0000FF")}};
  tProject.save(tOut,Mapping{{2,1},{3,2},{4,1}},tRack,PartEdits{{1,2}});
  check(Project::load(tOut).scene.faces.at(0).tool==2,"standard part export");
  QByteArray tBad = tModel;
  tBad.replace("pindex=\"0\"","pindex=\"9\"");
  tZip = zip_open(tPath.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
  check(tZip,"invalid group fixture");
  add(tZip,"3D/3dmodel.model",tBad);
  check(zip_close(tZip)==0,"invalid index fixture");
  bool tRejected = false;
  try { Project::load(tPath); }
  catch (const std::exception &) { tRejected = true; }
  check(tRejected,"accepted invalid material index");

  const QByteArray tCura = tStart + R"(<object id="3"><metadatagroup>
      <metadata name="cura:extruder_nr">1</metadata></metadatagroup>)" + tMesh + tEnd;
  const QByteArray tStack = "[metadata]\nposition = 1\n[containers]\n4 = ocean\n";
  const QByteArray tMaterial = "<fdmmaterial><metadata><color_code>#123ABC</color_code></metadata></fdmmaterial>";
  for (int i = 0; i < 3; ++i)
  {
    tZip = zip_open(tPath.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
    check(tZip,"Cura archive");
    add(tZip,"3D/3dmodel.model",tCura);
    add(tZip,"Cura/right.extruder.cfg",tStack);
    if (i)
      add(tZip,i == 1 ? "Cura/ocean.fdm_material" : "Cura/ocean.xml.fdm_material",tMaterial);
    check(zip_close(tZip)==0,"Cura fixture");
    const Project tLoaded = Project::load(tPath);
    check(tLoaded.format==Project::Cura && tLoaded.used==QSet<int>{2} &&
          tLoaded.scene.faces.first().tool==2 && tLoaded.colors.value(2)==(i ? QColor("#123ABC") : QColor()),
          "Cura extruder and optional embedded material");
    check(tLoaded.previewColors().value(2).isValid() && tLoaded.suggestedColors.isEmpty()==bool(i),
          "Cura suggestion must never replace an embedded color");
    tLoaded.save(tOut,Mapping{{2,1}},tRack);
    check(Project::load(tOut).used==QSet<int>{1},"Cura export");
  }
}

/** Exercise sparse numeric metadata, painted faces above eight and tool reuse
 * together. The two split children use tools 9 and 16. */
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
  QByteArray tParts = "<config><object id='1'><metadata key='extruder' value='150'/>";
  for (int i = 1; i <= 12; ++i)
    tParts += "<volume firstid='" + QByteArray::number(i + 1) + "' lastid='" +
              QByteArray::number(i + 1) + "'><metadata key='extruder' value='" +
              QByteArray::number(i) + "'/></volume>";
  tParts += "</object></config>";
  QByteArray tConfig = "; perimeter_extruder = 12\n; filament_colour = ";
  Palette tColors;
  for (int i = 1; i <= 16; ++i)
  {
    if (i > 1)
      tConfig += ";";
    tColors[i] = aRack.value((i - 1) % 8 + 1);
    tConfig += tColors.value(i).name().toUtf8();
  }
  add(tZip, "3D/3dmodel.model", tModel);
  add(tZip, "Metadata/Slic3r_PE.config", tConfig);
  add(tZip, "Metadata/Slic3r_PE_model.config", tParts);
  check(zip_close(tZip) == 0, "multi-tool fixture close");
  const Project tProject = Project::load(tFile);
  check(tProject.used.size() == 14 && tProject.used.contains(150), "source IDs");
  check(tProject.colors.size() == 16 &&
            tProject.colors.value(12).rgb() == tColors.value(12).rgb(),
        "source palette");
  check(tProject.scene.faces.size() == 3 && tProject.scene.faces.at(0).tool == 9 &&
            tProject.scene.faces.at(1).tool == 16 && tProject.scene.faces.at(2).tool == 150,
        "source mesh");
  Palette tUsed;
  for (int i : tProject.used)
    tUsed[i] = tProject.colors.value(i);
  tUsed[150] = aRack.value(6);
  Mapping tMap = Project::match(tUsed, aRack);
  check(tMap.size() == 14 && tMap.value(9) == 1 && tMap.value(16) == 8 && tMap.value(150) == 6 &&
            tMap.value(12) == 4,
        "nearest shared tools");
  tMap[9] = 7;
  SaveProbe tProgress;
  tProject.save(tOut, tMap, aRack, PartEdits(), &tProgress);
  check(tProgress.last == 99 && tProgress.mapped && tProgress.compressed && tProgress.verified &&
            tProgress.written,
        "missing save stage");
  Project tResult = Project::load(tOut);
  check(tResult.colors.size() == 8 && tResult.used.size() == 8, "output palette");
  for (int i : tResult.used)
    check(i >= 1 && i <= 8, "invalid physical tool");
  check(tResult.scene.faces.size() == 3 && tResult.scene.faces.at(0).tool == 7 &&
            tResult.scene.faces.at(1).tool == 8 && tResult.scene.faces.at(2).tool == 6,
        "saved mesh");
  check(readEntry(tOut, "Metadata/Slic3r_PE.config").contains("perimeter_extruder = 4"),
        "feature assignment");
  for (int tStop : {20, 57, 70, 99})
  {
    SaveProbe tCancel;
    tCancel.stopAt = tStop;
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
    check(tStopped && Project::load(tOut).digest == tResult.digest,
          "canceled save replaced output");
  }
  Palette tWide = aRack;
  for (QColor &tColor : tWide)
    tColor = QColor::fromRgb(tColor.rgb());
  for (int i = 9; i <= Project::MaxTools; ++i)
    tWide[i] = QColor::fromRgb(i,70,140);
  const Palette tPaintSource{{9,tWide.value(36)},{150,tWide.value(35)}};
  const Mapping tLimited = Project::match(tPaintSource,tWide);
  check(tLimited.value(9)==36 && tLimited.value(150)==35,"paint-aware auto-match");
  Mapping tWideMap = tMap;
  tWideMap[150] = 36;
  tWideMap[9] = 18;
  const QString tWideFile = aDir + "/wide.3mf";
  tProject.save(tWideFile,tWideMap,tWide);
  const Project tWideResult = Project::load(tWideFile);
  check(tWideResult.colors==tWide && tWideResult.scene.faces.at(0).tool==18 &&
        tWideResult.scene.faces.at(2).tool==36,"large rack and object tool");
  // Two virtual extruders beyond all 36 spools, including split paint and a gradient.
  const QJsonArray tMixes = QJsonDocument::fromJson(R"([
    {"kind":"fullspectrum","components":[{"extruder":1,"ratio":0.25},{"extruder":2,"ratio":0.75}]},
    {"kind":"gradient","minz":1,"maxz":20,"components":[{"extruder":3,"position":0},
      {"extruder":1,"position":0.3},{"extruder":36,"position":1}]}])").array();
  check(tMixes.size()==2 && ColorMix::valid(tMixes,36) && !ColorMix::valid(tMixes,35),
        "missing physical gradient component");
  const QString tMixed = aDir + "/mix.3mf";
  tProject.save(tMixed,tWideMap,tWide,PartEdits{{1,37},{2,38}},nullptr,tMixes);
  const Project tMixFile = Project::load(tMixed);
  check(tMixFile.scene.faces.at(0).tool==37 && tMixFile.scene.faces.at(1).tool==38 &&
        tMixFile.colors.size()==38 && tMixFile.mixes.size()==2,"ColorMix painted leaves");
  const QJsonObject tJson = QJsonDocument::fromJson(
      readEntry(tMixed,"Metadata/Prusa_Slicer_full_spectrum.json")).object();
  check(tJson.value("version").toInt()==1 && tJson.value("physical_extruders").toArray().size()==36 &&
        tJson.value("virtual_extruders").toArray().at(0).toObject().value("id").toInt()==37 &&
        tMixFile.mixes.at(1).toObject().value("minz").toInt()==1 &&
        tMixFile.mixes.at(1).toObject().value("components")==tMixes.at(1).toObject().value("components"),
        "FullSpectrum v1 metadata");
  check(readEntry(tMixed,"Metadata/Slic3r_PE.config").count('#')==36,"physical spools only");
  check(Project::match(Palette{{1,tMixFile.colors.value(37)}},tMixFile.colors).value(1)==37,
        "auto-match virtual color");
  Mapping tIdentityMix;
  for (int i : tMixFile.used)
    tIdentityMix[i] = i;
  tMixFile.save(tWideFile,tIdentityMix,tWide,{},nullptr,tMixFile.mixes);
  check(Project::load(tWideFile).mixes==tMixFile.mixes,"replace existing recipes");
  tIdentityMix[37] = 1;
  tIdentityMix[38] = 2;
  tMixFile.save(tWideFile,tIdentityMix,tWide);
  check(Project::load(tWideFile).mixes.isEmpty(),"remove unused ColorMix metadata");

  // Paint different leaves of the same split triangle independently.
  const PartEdits tOverrides{{1,36},{2,17}};
  tProject.save(tWideFile,tWideMap,tWide,tOverrides);
  const QByteArray tPaintXml = readEntry(tWideFile,"3D/3dmodel.model");
  check(tPaintXml.contains("00EC13EC1") && tPaintXml.contains("MmPaintingVersion\">2<") &&
        tPaintXml.count("MmPaintingVersion")==1,"version 2 split paint wire format");
  const Project tRepainted = Project::load(tWideFile);
  check(tRepainted.scene.faces.at(0).tool==36 && tRepainted.scene.faces.at(1).tool==17,
        "split leaf round trip");
  tRepainted.save(aDir+"/lower.3mf",Mapping{{36,3},{17,4},{1,1},{2,2},{3,3},{4,4},
      {5,5},{6,6},{7,7},{8,8},{18,2}},aRack);
  const QByteArray tLowXml = readEntry(aDir+"/lower.3mf","3D/3dmodel.model");
  check(tLowXml.contains("MmPaintingVersion\">1<") && tLowXml.contains("1C0C1"),
        "downgrade after low-tool remap");
  // PrinterCatalog emitted EC and FC without an extension byte. Make
  // sure the old split tree keeps both leaves when upgraded on save.
  tModel.replace("DC6C1","FCEC1");
  const QString tLegacyPath = aDir + "/legacy.3mf";
  tZip = zip_open(tLegacyPath.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
  check(tZip,"legacy fixture");
  add(tZip,"3D/3dmodel.model",tModel);
  add(tZip,"Metadata/Slic3r_PE.config",tConfig);
  add(tZip,"Metadata/Slic3r_PE_model.config",tParts);
  check(zip_close(tZip)==0,"legacy fixture close");
  const Project tLegacy = Project::load(tLegacyPath);
  check(tLegacy.scene.faces.at(0).tool==17 && tLegacy.scene.faces.at(1).tool==18,
        "legacy T17 and T18");
  Mapping tIdentity;
  for (int i : tLegacy.used)
    tIdentity[i] = i <= 36 ? i : 1;
  tLegacy.save(tWideFile,tIdentity,tWide);
  check(readEntry(tWideFile,"3D/3dmodel.model").contains("01EC00EC1"),"upgrade legacy paint");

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
  check(tRejected && Project::load(tOut).digest == tResult.digest, "out of range target");
}
/** Simulate moving the JSON between independent installations. */
void checkTransfer(const QString &aDir, const PrinterProfiles &aSource, const Palette &aDefaults)
{
  const QString tAll = aDir + "/all.json";
  const QString tOne = aDir + "/single.json";
  ProfileTransfer::write(tAll,aSource,true);
  ProfileTransfer::write(tOne,aSource,false);
  QFile tExport(tAll);
  check(tExport.open(QIODevice::ReadOnly),"open profile export");
  QJsonObject tLegacy = QJsonDocument::fromJson(tExport.readAll()).object();
  tExport.close();
  check(tLegacy.value("format").toString()=="3MFColorMixMapper.PrinterProfiles","profile export identity");
  tLegacy["format"] = "IndxMapper.PrinterProfiles";
  QFile tOldFile(aDir + "/legacy.json");
  check(tOldFile.open(QIODevice::WriteOnly),"create old export");
  tOldFile.write(QJsonDocument(tLegacy).toJson());
  tOldFile.close();
  PrinterProfiles tLocal;
  tLocal.printers.append(PrinterProfile{"FAST","custom",2,aDefaults,QString()});
  const ProfileTransfer::Import tOneImport = ProfileTransfer::read(tOne,tLocal);
  check(tOneImport.added == QStringList{"Fast (2)"} && tOneImport.renamed == 1 &&
        tOneImport.profiles.printers.at(1).targetId == aSource.outputTarget(),"single profile conflict");
  ProfileTransfer::Import tBatch = ProfileTransfer::read(tAll,tLocal);
  check(ProfileTransfer::read(tOldFile.fileName(),tLocal).profiles==tBatch.profiles,
        "import profiles from previous versions");
  check(tBatch.added.size()==aSource.printers.size() && tBatch.profiles.active==0 &&
        tBatch.profiles.printers.first()==tLocal.printers.first(),"keep receiving profiles");
  check(tBatch.profiles.printers.at(1)==aSource.printers.first() &&
        tBatch.profiles.printers.at(4)==aSource.printers.at(3),"hidden colors and 36-slot rack");
  tBatch.profiles.active = tBatch.preferred;
  const QString tPath = aDir + "/destination.ini";
  {
    QSettings tStore(tPath,QSettings::IniFormat);
    check(tBatch.profiles.save(tStore),"persist imported profiles");
  }
  QSettings tStore(tPath,QSettings::IniFormat);
  PrinterProfiles tRestored;
  tRestored.load(tStore,aDefaults);
  check(tRestored==tBatch.profiles && tRestored.outputTarget()==aSource.outputTarget(),
        "restore transferred profile and nozzle");
  const ProfileTransfer::Import tRepeat = ProfileTransfer::read(tAll,tRestored);
  check(tRepeat.added.isEmpty() && tRepeat.skipped==aSource.printers.size() &&
        tRepeat.profiles==tRestored,"idempotent import");

  QJsonObject tRoot = QJsonObject::fromVariantMap(aSource.toVariantMap());
  tRoot.insert("format","3MFColorMixMapper.PrinterProfiles");
  tRoot.insert("version",1);
  for (int i=0; i<6; ++i)
  {
    QJsonObject tBad = tRoot;
    QJsonArray tItems = tRoot.value("printers").toArray();
    QJsonObject tLast = tItems.last().toObject();
    if (i==0) tBad["version"] = 2;
    if (i==1) tLast["count"] = 37;
    if (i==2) tLast["targetId"] = "unknown machine";
    if (i==3) tLast["name"] = aSource.printers.first().name;
    if (i==4)
    {
      QJsonArray tColors = tLast.value("colors").toArray();
      tColors[35] = "wrong";
      tLast["colors"] = tColors;
    }
    tItems[tItems.size()-1] = tLast;
    tBad["printers"] = tItems;
    QFile tFile(tOne);
    check(tFile.open(QIODevice::WriteOnly),"bad transfer fixture");
    tFile.write(i==5 ? QByteArray("{bad") : QJsonDocument(tBad).toJson());
    tFile.close();
    bool tFailed = false;
    try { ProfileTransfer::read(tOne,tLocal); }
    catch (const std::runtime_error &) { tFailed = true; }
    check(tFailed && tLocal.printers.size()==1,"reject invalid transfer without partial application");
  }
}

/** Use an isolated file so this test never touches the user's profiles. */
void checkPrinterProfiles(const QString &aPath)
{
  Palette tDefaults;
  for (int i = 1; i <= Project::MaxTools; ++i)
    tDefaults[i] = QColor::fromRgb(i, 10, 20);
  PrinterProfiles tProfiles;
  {
    QSettings tStore(aPath, QSettings::IniFormat);
    tStore.setValue("printer/toolCount", 5);
    tStore.setValue("printer_tool_2", "#123456");
    tStore.setValue("printer_tool_8", "#998877");
    tProfiles.load(tStore, tDefaults);
    check(tProfiles.printers.size() == 1 && tProfiles.printers.at(0).rack().size() == 5 &&
              tProfiles.printers.at(0).colors.value(2) == QColor("#123456"),
          "single-rack migration");
    tProfiles.printers[0].name = "Bench / MK4S";
    tProfiles.printers[0].preset = "mmu3";
    check(tProfiles.contains("bench / mk4s"), "duplicate printer names");
    tProfiles.printers.append(PrinterProfile{"Second printer", "ams1", 4, tDefaults, QString()});
    tProfiles.printers.append(PrinterProfile{"H3C", "h3c9", 9, tDefaults, QString()});
    tProfiles.printers.append(PrinterProfile{"Expanded", "atom_36", 36, tDefaults, QString()});
    check(tProfiles.outputTarget().isEmpty(),"legacy profile must keep original");
    tProfiles.printers[0].targetId = "Original Prusa MK4S MMU3 0.4 nozzle";
    tProfiles.printers.append(PrinterProfile{"Fine","indx8",8,tDefaults,
        "Prusa CORE One INDX 8T HF0.4 nozzle"});
    tProfiles.printers.append(PrinterProfile{"Fast","indx8",8,tDefaults,
        "Prusa CORE One INDX 8T HF0.6 nozzle"});
    tProfiles.active = 5;
    check(tProfiles.save(tStore), "save profiles");
  }
  QSettings tStore(aPath, QSettings::IniFormat);
  PrinterProfiles tLoaded;
  tLoaded.load(tStore, tDefaults);
  check(tLoaded == tProfiles && tLoaded.printers.at(0).colors.value(8) == QColor("#998877"),
        "profile round trip with hidden colors");
  checkTransfer(QFileInfo(aPath).absolutePath(),tLoaded,tDefaults);
  check(tLoaded.outputTarget()=="Prusa CORE One INDX 8T HF0.6 nozzle","restore active nozzle");
  tLoaded.active = 4;
  check(tLoaded.outputTarget()=="Prusa CORE One INDX 8T HF0.4 nozzle","independent nozzle");
  tLoaded.printers[4].targetId.clear();
  check(tLoaded.save(tStore),"save keep original");
  tLoaded.load(tStore,tDefaults);
  check(tLoaded.outputTarget().isEmpty() && tLoaded.printers.at(5).targetId==tProfiles.outputTarget(),
        "clear only the active printer");
  QVariantMap tData = tStore.value("printer/profilesV1").toMap();
  QVariantList tEntries = tData.value("printers").toList();
  QVariantMap tOld = tEntries.at(0).toMap();
  tOld.remove("targetId");
  tEntries[0] = tOld;
  QVariantMap tMismatch = tEntries.at(1).toMap();
  tMismatch["targetId"] = tProfiles.outputTarget();
  tEntries[1] = tMismatch;
  QVariantMap tUnknown = tEntries.at(5).toMap();
  tUnknown["targetId"] = "Retired printer";
  tEntries[5] = tUnknown;
  tData["printers"] = tEntries;
  tStore.setValue("printer/profilesV1",tData);
  tLoaded.load(tStore,tDefaults);
  check(tLoaded.printers.at(0).targetId.isEmpty() && tLoaded.printers.at(1).targetId.isEmpty() &&
        tLoaded.printers.at(5).targetId.isEmpty() && tLoaded.printers.at(0).colors.value(2)==QColor("#123456"),
        "old, incompatible and unknown targets safely keep original");
  QSet<QString> tKeys;
  for (const PrinterPreset &tPreset : printerPresets())
  {
    check(!tKeys.contains(tPreset.key) && tPreset.count >= 0 &&
              tPreset.count <= Project::MaxTools, "invalid printer preset");
    tKeys.insert(tPreset.key);
  }
}
/** Studio fixture with an external component, another member using the same
 * local ID, nested transform, part override and split triangle. */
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
  zip_t *tZip = zip_open(tIn.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
  check(tZip,"Studio archive");
  add(tZip,"3D/3dmodel.model",tRoot);
  add(tZip,"3D/Objects/a.model",tMesh);
  add(tZip,"3D/Objects/b.model",tMesh);
  add(tZip,"Metadata/model_settings.config",tConfig);
  add(tZip,"Metadata/project_settings.config",tSettings);
  check(zip_close(tZip)==0,"Studio archive creation");
  Project tProject = Project::load(tIn);
  check(tProject.isStudio() && tProject.colors.value(1) == QColor("#112233") &&
            tProject.used == QSet<int>({1,2,3}),"Studio colors");
  const QVector<Face> &tFaces = tProject.scene.faces;
  check(tFaces.size()==12 && tFaces.at(2).a==QVector3D(15,2,3) &&
            tFaces.at(8).a==QVector3D(5,0,0) && tFaces.at(2).tool==3 &&
            tFaces.at(1).tool==2 && tFaces.at(0).tool==1,"Studio instance or split paint");
  Palette tRack = {{1, QColor("#993300")},{2, QColor("#112233")}};
  Mapping tMap = Project::match(tProject.colors,tRack);
  tMap[3] = 2;
  PartEdits tEdits;
  tEdits[tFaces.at(2).leaf] = 1;
  tProject.outputTarget = "Original Prusa XL - 2T Input Shaper 0.4 nozzle";
  tProject.save(tOut,tMap,tRack,tEdits);
  Project tSaved = Project::load(tOut);
  check(tSaved.printerModel=="XL2IS" && tSaved.printerId==tProject.outputTarget,"Studio printer target");
  check(!tSaved.isStudio() && tSaved.colors==tRack && tSaved.scene.faces.at(2).tool==1 &&
            tSaved.scene.faces.at(8).tool==2 && tSaved.scene.faces.at(0).tool==2,
        "Converted profile, reused component or part override");
  const QByteArray tXml = readEntry(tOut,"3D/3dmodel.model");
  QDomDocument tDoc;
  check(tDoc.setContent(tXml) && tXml.contains("slic3rpe:mmu_segmentation") &&
            !tXml.contains("paint_color") && !tXml.contains("p:path"),"Prusa model XML");
  check(!readEntry(tOut,"Metadata/Slic3r_PE.config").contains("machine_start_gcode"),
        "Studio commands leaked into output");

  // Orca also writes standalone objects with a part ID independent of the mesh ID.
  QByteArray tInline = tMesh;
  tInline.replace("<resources>", "<metadata name='Application'>OrcaSlicer</metadata><resources>");
  tInline.replace("</model>","<build><item objectid='2'/></build></model>");
  QByteArray tInlineConfig = tConfig;
  tInlineConfig.replace("object id=\"1\"", "object id=\"2\"");
  tInlineConfig.replace("part id=\"2\"", "part id=\"1\"");
  tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
  check(tZip,"Orca archive");
  add(tZip,"3D/3dmodel.model",tInline);
  add(tZip,"Metadata/model_settings.config",tInlineConfig);
  add(tZip,"Metadata/project_settings.config",tSettings);
  check(zip_close(tZip)==0,"Orca archive creation");
  tProject = Project::load(tIn);
  check(tProject.scene.faces.size()==3 && tProject.scene.faces.at(2).tool==3,"Orca volume");
  tProject.save(tOut,tMap,tRack);
  check(Project::load(tOut).scene.faces.at(2).tool==2,"Orca remap");
  // OrcaBadge has assignments but an empty project_settings.config object.
  const QByteArray tEmpty = "{}";
  tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
  check(tZip,"Orca missing palette archive");
  add(tZip,"3D/3dmodel.model",tInline);
  add(tZip,"Metadata/model_settings.config",tInlineConfig);
  add(tZip,"Metadata/project_settings.config",tEmpty);
  check(zip_close(tZip)==0,"Orca missing palette fixture");
  const Project tBlank = Project::load(tIn);
  const Palette tPreview = tBlank.previewColors();
  check(tBlank.colors.isEmpty() && tPreview.size()==3 &&
        tPreview.value(1).isValid() && tPreview.value(1)!=tPreview.value(2) &&
        tPreview==Project::load(tIn).previewColors(),"distinct stable preview colors");
  tInline.replace("841","6FCEC1"); // Studio T17, T24.
  tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
  check(tZip,"high Studio archive");
  add(tZip,"3D/3dmodel.model",tInline);
  add(tZip,"Metadata/model_settings.config",tInlineConfig);
  add(tZip,"Metadata/project_settings.config",tSettings);
  check(zip_close(tZip)==0,"high Studio archive close");
  tProject = Project::load(tIn);
  check(tProject.scene.faces.at(0).tool==17 && tProject.scene.faces.at(1).tool==24,
        "Studio extended paint");
  for (int i=3; i<=36; ++i)
    tRack[i] = QColor::fromRgb(i,100,150);
  tMap[17]=19;
  tMap[24]=35;
  tProject.save(tOut,tMap,tRack,PartEdits{{3,36}});
  tSaved = Project::load(tOut);
  check(tSaved.scene.faces.at(0).tool==19 && tSaved.scene.faces.at(1).tool==35 &&
        tSaved.scene.faces.at(2).tool==36,"Studio high tool export");
  const QJsonArray tRecipe = QJsonDocument::fromJson(R"([{"kind":"fullspectrum","components":[
      {"extruder":1,"ratio":0.2},{"extruder":2,"ratio":0.3},{"extruder":36,"ratio":0.5}]}])").array();
  tProject.save(tOut,tMap,tRack,PartEdits{{3,37}},nullptr,tRecipe);
  tSaved = Project::load(tOut);
  check(tSaved.scene.faces.at(2).tool==37 && tSaved.mixes.size()==1,"Studio ColorMix export");
  tZip = zip_open(tIn.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
  check(tZip,"broken fixture");
  add(tZip,"3D/3dmodel.model",tRoot);
  add(tZip,"Metadata/project_settings.config",tSettings);
  check(zip_close(tZip)==0,"broken fixture close");
  bool tRejected = false;
  try { Project::load(tIn); }
  catch (const std::exception &) { tRejected = true; }
  check(tRejected,"accepted missing Studio component");
}
/** Sparse plate IDs, an empty plate, two instances of the same object and
 * a third object used on only one plate. The build order interleaves IDs. */
void checkPlates(const QString &aDir)
{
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
  for (int tPass = 0; tPass < 3; ++tPass)
  {
    zip_t *tZip = zip_open(tPath.toUtf8(),ZIP_CREATE | ZIP_TRUNCATE,nullptr);
    check(tZip,"plates fixture");
    QByteArray tParts = tConfig;
    if (tPass == 2)
      tParts.replace("instance_id\" value=\"1", "instance_id\" value=\"0");
    add(tZip,"3D/3dmodel.model",tRoot);
    add(tZip,"3D/Objects/a.model",tMesh);
    if (tPass != 1)
      add(tZip,"3D/Objects/b.model",tMesh);
    add(tZip,"Metadata/model_settings.config",tParts);
    add(tZip,"Metadata/project_settings.config",tSettings);
    check(zip_close(tZip) == 0,"write plates");
    if (tPass < 2)
    {
      Project tList = Project::load(tPath,nullptr,-1);
      check(tList.needsPlate() && tList.plates.size()==2 && !tList.plates.contains(2) &&
            tList.plates.value(4).contains("Pair") && tList.scene.faces.isEmpty(),"plate picker");
      check(tList.plateCounts.value(4)==2 && tList.plateNames.value(4)=="Pair" &&
            tList.plateImages.value(4).value(0)=="metadata/pair.png" &&
            tList.plateImages.value(4).contains("metadata/plate_4_small.png") &&
            !tList.plateImages.contains(2),"thumbnail paths use occupied plate IDs");
      Project tFirst = Project::load(tPath,nullptr,1);
      check(tFirst.used == QSet<int>({1}) && tFirst.scene.faces.size()==1 &&
            tFirst.scene.faces.first().a == QVector3D(20,30,0),"first plate isolation");
    }
    if (tPass)
    {
      bool tRejected = false;
      try { Project::load(tPath,nullptr,4); }
      catch (const std::exception &) { tRejected = true; }
      check(tRejected,"missing component or duplicate membership was accepted");
      continue;
    }
    Project tSelected = Project::load(tPath,nullptr,4);
    check(tSelected.suggestedName().endsWith("plates_plate4_mapped.3mf"),"plate filename");
    const QVector<Face> &tFaces = tSelected.scene.faces;
    check(tFaces.size()==2 && tFaces[0].tool==2 && tFaces[1].tool==1 &&
          tFaces[1].a-tFaces[0].a == QVector3D(40,10,2) &&
          tFaces[1].b-tFaces[1].a == QVector3D(0,2,0) &&
          tFaces[0].a.x() > 0 && tFaces[1].a.x() < 200,"instance placement");
    const Palette tRack = {{1,Qt::red},{2,Qt::blue}};
    tSelected.save(tSelected.suggestedName(),Mapping{{1,2},{2,1}},tRack);
    Project tOutput = Project::load(tSelected.suggestedName());
    check(!tOutput.isStudio() && tOutput.plates.isEmpty() && tOutput.scene.faces.size()==2 &&
          tOutput.scene.faces[0].tool==1 && tOutput.scene.faces[1].tool==2,"plate round trip");
    tSelected.save(tSelected.suggestedName(),Mapping{{1,2},{2,1}},tRack,PartEdits{{2,1}});
    check(Project::load(tSelected.suggestedName()).scene.faces[1].tool==1,"plate part edit");
  }
}
} // namespace
int main()
{
  try
  {
    QTemporaryDir tDir;
    checkPrinterProfiles(tDir.filePath("profiles.ini"));
    QString tFile = tDir.filePath("two.parts.3mf");
    create(tFile, "841");
    Project tProject = Project::load(tFile);
    check(tProject.used == QSet<int>({1, 2, 3, 8}), "tool discovery");
    check(tProject.paintTools==QSet<int>({1,2,8}),"metadata-only paint discovery");
    check(tProject.colors.value(2) == QColor(Qt::green), "read colors");
    Palette tRack;
    for (int i = 1; i <= 8; ++i)
      tRack[i] = QColor::fromHsv((i - 1) * 45, 255, 255).toRgb();
    const QString tRetargeted = tDir.filePath("target.3mf");
    const QJsonObject tCatalog = PrinterTarget::catalog();
    check(!tCatalog.isEmpty(),"missing target catalog");
    for (const QString &tName : tCatalog.keys())
    {
      check(!QImage(PrinterTarget::image(tName)).isNull(),"missing printer image");
      Project tCopy = tProject;
      tCopy.outputTarget = tName;
      const int tCount = PrinterTarget::count(tName);
      check(tCount > 0 && tCount <= 8,"unexpected physical slot count");
      Palette tTools;
      for (int i = 1; i <= tCount; ++i)
        tTools[i] = QColor(tRack.value(i).name());
      Mapping tAssignments;
      for (int i : tCopy.used)
        tAssignments[i] = qMin(i,tCount);
      tCopy.save(tRetargeted,tAssignments,tTools);
      const Project tRead = Project::load(tRetargeted);
      check(tRead.printerId == tName && !tRead.printerModel.isEmpty() &&
            !tRead.printerVariant.isEmpty() && tRead.extruderColors == tTools &&
            tRead.filamentColors == tTools,"printer or palette round trip");
    }
    const QString tIndx = "Prusa CORE One INDX 8T HF0.4 nozzle";
    const QByteArray tNew = PrinterTarget::apply("; printer_model = OLD\n; start_gcode = OLD\n"
        "; printer_settings_id = OLD\n; printer_variant = OLD\n; layer_height = 0.13\n",tIndx,tRack);
    check(!tNew.contains("= OLD") && tNew.contains("printer_model = COREONE_INDX8T") &&
          tNew.contains("printer_variant = HF0.4") && tNew.contains("layer_height = 0.13"),
          "stale printer settings or missing print settings");
    check(PrinterTarget::apply(tNew,QString(),tRack)==tNew,"keep original");
    bool tFailed = false;
    try { PrinterTarget::apply(tNew,tIndx,Palette{{1,Qt::red}}); }
    catch (const std::runtime_error &) { tFailed = true; }
    check(tFailed,"incompatible printer tool count accepted");
    checkPrusaColors(tDir.path());
    checkOtherFormats(tDir.path());
    checkManyTools(tDir.path(), tRack);
    for (int tCount = 1; tCount <= Project::MaxTools; ++tCount)
    {
      Palette tPhysical, tInputs;
      for (int i = 1; i <= tCount; ++i)
        tPhysical[i] = QColor::fromRgb(QColor::fromHsv((i * 9) % 360, 200, 240).rgb());
      for (int i = 1; i <= tCount; ++i)
        tInputs[i] = tPhysical.value(tCount + 1 - i);
      Mapping tReverse = Project::match(tInputs, tPhysical);
      for (int i = 1; i <= tCount; ++i)
        check(tReverse.value(i) == tCount + 1 - i, "variable rack matching");
      tInputs[150] = tPhysical.value(tCount);
      check(Project::match(tInputs, tPhysical).value(150) == tCount, "variable shared match");

      Mapping tShared;
      for (int i : tProject.used)
        tShared[i] = tCount;
      const QString tPath = tDir.filePath(QString("rack%1.3mf").arg(tCount));
      tProject.save(tPath, tShared, tPhysical);
      Project tSaved = Project::load(tPath);
      check(tSaved.used == QSet<int>({tCount}) && tSaved.colors == tPhysical, "rack export");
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
    check(tModel.contains("mmu_segmentation=\"45C1\"") &&
              tModel.contains("mmu_segmentation=\"8\"") && tModel.contains("xmlns:slic3rpe="),
          "split or whole paint");
    check(readEntry(tOut, "Metadata/asset.bin") == "unchanged", "asset");
    check(readEntry(tOut, "Metadata/Slic3r_PE.config").contains("perimeter_extruder = 8"),
          "feature override");
    QDomDocument tDom;
    check(bool(tDom.setContent(readEntry(tOut, "Metadata/Slic3r_PE_model.config"))), "XML");
    QDomNodeList tList = tDom.elementsByTagName("metadata");
    check(tList.at(0).toElement().attribute("value") == "6" &&
              tList.at(1).toElement().attribute("value") == "1" &&
              tList.at(2).toElement().attribute("value") == "0",
          "parts");
    check(Project::load(tOut).colors.size() == 8, "palette");
    check(Project::load(tFile).digest == tProject.digest, "original changed");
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
    for (int i : tMap.keys())
      tMap[i] = 5;
    tProject.save(tOut, tMap, tRack);
    check(Project::load(tOut).used == QSet<int>({5}), "manual merge");
    Palette tSource;
    for (int i = 1; i <= 8; ++i)
      tSource[i] = tRack[9 - i];
    Mapping tMatch = Project::match(tSource, tRack);
    for (int i = 1; i <= 8; ++i)
      check(tMatch.value(i) == 9 - i, "eight-way matching");
    tSource[1] = tSource[2];
    tMatch = Project::match(tSource, tRack);
    check(tMatch[1] != tMatch[2], "duplicate match");
    for (QByteArray tBad : {QByteArray("C"), QByteArray("41"), QByteArray("Z"),
                            QByteArray("EC"), QByteArray("0EC"), QByteArray("FFEC")})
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
  catch (const std::exception &e)
  {
    std::cerr << e.what() << std::endl;
    return 1;
  }
  return 0;
}

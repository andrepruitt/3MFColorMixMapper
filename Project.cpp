#include "ColorMix.h"
#include "PaintCodec.h"
#include "PrinterTarget.h"
#include "StudioImport.h"
#include "Project.h"
#include <QCryptographicHash>
#include <QDir>
#include <QDomDocument>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <cmath>
#include <exception>
#include <memory>
#include <stdexcept>
#include <zip.h>

namespace
{
/** Avoid constructing a QString for every successful XML validation. */
void require(bool aOk, const char *aMessage)
{
  if (!aOk)
    throw std::runtime_error(aMessage);
}
void require(bool aOk, const QString &aMessage)
{
  if (!aOk)
    throw std::runtime_error(aMessage.toStdString());
}

/** Express a nested pass as a fraction of the enclosing file operation. */
class ProgressRange : public LoadProgress
{
  LoadProgress *mParent;
  int mFirst, mLast, mHighWater = 0;
  QString mStage;

public:
  ProgressRange(LoadProgress *aParent, int aFirst, int aLast, const QString &aStage = QString())
      : mParent(aParent), mFirst(aFirst), mLast(aLast), mStage(aStage)
  {
  }
  void report(int aPercent, const QString &aStage = QString()) override
  {
    mHighWater = qMax(mHighWater, aPercent);
    if (mParent)
      mParent->report(mFirst + (mLast - mFirst) * mHighWater / 100,
                      mStage.isEmpty() ? aStage : mStage);
  }
};

#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
/** A C callback must never unwind through libzip. Propagate cancellation
 * after zip_close, while the new archive is still a temporary copy. */
struct ArchiveProgress
{
  LoadProgress *sink = nullptr;
  std::exception_ptr failure;
  static void update(zip_t *, double aFraction, void *aData) noexcept
  {
    ArchiveProgress &tState = *static_cast<ArchiveProgress *>(aData);
    if (!tState.failure)
    {
      try
      {
        tState.sink->report(80 + int(20 * aFraction),
                            QStringLiteral("Compressing the mapped archive"));
      }
      catch (...)
      {
        tState.failure = std::current_exception();
      }
    }
  }
};
#endif

QByteArray fingerprint(const QString &aFile, LoadProgress *aProgress = nullptr)
{
  QFile tFile(aFile);
  QCryptographicHash tHash(QCryptographicHash::Sha256);
  require(tFile.open(QIODevice::ReadOnly), "Cannot read the project.");
  const qint64 tSize = qMax<qint64>(1, tFile.size());
  while (!tFile.atEnd())
  {
    const QByteArray tChunk = tFile.read(1024 * 1024);
    require(!tChunk.isEmpty(), "Cannot read the project.");
    tHash.addData(tChunk);
    if (aProgress)
      aProgress->report(int(qMin<qint64>(5, 5 * tFile.pos() / tSize)),
                        QStringLiteral("Checking the project file"));
  }
  require(tFile.error() == QFileDevice::NoError, "Cannot read the project.");
  return tHash.result();
}

/** State zero inherits the base assignment. Never feed a mapped state back into the map. */
int translate(int aId, Project &aProject, const Mapping *aMap)
{
  if (aId < 0)
    throw std::runtime_error(QString("Invalid source tool %1.").arg(aId).toStdString());
  if (aId)
  {
    aProject.used.insert(aId);
    require(!aMap || aMap->contains(aId), "Incomplete tool mapping.");
  }
  return aMap && aId ? aMap->value(aId) : aId;
}

/** PrusaSlicer TriangleSelector stores the root in the rightmost hex digit.
 * Each split consumes one pending node and introduces splitSides + 1 children.
 * Copy split orientation unchanged and replace only the leaf states. */
QString paint(const QString &aText, Project &aProject, const Mapping *aMap,
              const PartEdits &aEdits, int &aLeaf, PaintCodec::Format aFormat,
              bool &aExtended)
{
  static const QString tDigits = QStringLiteral("0123456789ABCDEF");
  const QString tInput = aText.toUpper();
  QString tResult;
  int tPending = 1;
  for (int i = tInput.size() - 1; i >= 0; --i)
  {
    int tCode = tDigits.indexOf(tInput.at(i));
    require(tPending > 0 && tCode >= 0, "Malformed triangle paint.");
    int tSides = tCode & 3;
    if (tSides)
    {
      tPending += tSides;
      if (aMap)
        tResult += tInput.at(i);
    }
    else
    {
      --tPending;
      int tCursor = i;
      int tId = PaintCodec::leaf(tCode,tInput,tCursor,aFormat);
      i = tCursor;
      // Overrides already contain physical tool IDs. Never remap them twice.
      ++aLeaf;
      if (!aMap && tId)
        aProject.paintTools.insert(tId);
      tId = translate(tId, aProject, aMap);
      // Verification needs the decoded tool IDs, but no output paint stream.
      if (!aMap)
        continue;
      tId = aEdits.value(aLeaf, tId);
      PaintCodec::append(tResult,tId,aExtended);
    }
  }
  require(tPending == 0, "Incomplete split triangle paint.");
  std::reverse(tResult.begin(), tResult.end());
  return tResult;
}

/** Stream the mesh without constructing a DOM for millions of vertices.
 * Preserve original qualified names, including extension namespace declarations. */
QByteArray model(const QByteArray &aData, Project &aProject, const Mapping *aMap,
                 const PartEdits &aEdits, LoadProgress *aProgress = nullptr)
{
  QXmlStreamReader tReader(aData);
  tReader.setNamespaceProcessing(false);
  QByteArray tOutput;
  if (aMap)
    tOutput.reserve(aData.size());
  QXmlStreamWriter tWriter(&tOutput);
  bool tChanged = false;
  PaintCodec::Format tFormat = PaintCodec::Legacy;
  bool tExtended = false;
  bool tVersionSeen = false;
  int tMetadataOffset = -1;
  int tLeaf = 0;
  int tEvents = 0;
  while (!tReader.atEnd())
  {
    tReader.readNext();
    if (aProgress && (++tEvents % 4096) == 0)
      aProgress->report(25 + int(qMin<qint64>(75, 75 * tReader.characterOffset() /
                                                      qMax<qint64>(1, aData.size()))),
                        aMap ? QStringLiteral("Remapping tools and painted triangles")
                             : QStringLiteral("Checking tool assignments"));
    require(!tReader.isDTD(), "DTD declarations are unsupported.");
    if (tReader.isStartElement())
    {
      const QXmlStreamAttributes tAttrs = tReader.attributes();
      if (tReader.name() == QLatin1String("metadata") &&
          tAttrs.value("name") == QLatin1String("slic3rpe:MmPaintingVersion"))
      {
        require(!tVersionSeen && !tLeaf, "Duplicate or misplaced painting version.");
        tVersionSeen = true;
        tFormat = PaintCodec::version(tReader.readElementText());
        continue;
      }
      if (aMap)
        tWriter.writeStartElement(tReader.qualifiedName().toString());
      const bool tTriangle = tReader.qualifiedName() == QLatin1String("triangle") ||
                             tReader.qualifiedName().endsWith(QLatin1String(":triangle"));
      static const QString tPaintKey = QStringLiteral("slic3rpe:mmu_segmentation");
      if (!aEdits.isEmpty() &&
          (tReader.qualifiedName() == QLatin1String("model") ||
           tReader.qualifiedName().endsWith(QLatin1String(":model"))) &&
          !tAttrs.hasAttribute("xmlns:slic3rpe"))
        tWriter.writeAttribute("xmlns:slic3rpe", "http://schemas.slic3r.org/3mf/2017/06");
      bool tHasPaint = false;
      for (const QXmlStreamAttribute &tAttr : tAttrs)
      {
        require(tAttr.qualifiedName() != QLatin1String("paint_color"),
                "Convert this slicer's paint to PrusaSlicer format first.");
        if (!aMap && (!tTriangle || tAttr.qualifiedName() != tPaintKey))
          continue;
        QString tKey = tAttr.qualifiedName().toString();
        QString tValue = tAttr.value().toString();
        if (tTriangle && tKey == tPaintKey)
        {
          tHasPaint = true;
          QString tNew =
              paint(tValue.isEmpty() ? QString("0") : tValue, aProject, aMap, aEdits, tLeaf,tFormat,tExtended);
          tChanged |= aMap && tNew != tValue;
          tValue = tNew;
        }
        if (aMap)
          tWriter.writeAttribute(tKey, tValue);
      }
      if (aMap && tMetadataOffset < 0)
      {
        // Close the root start tag. The required version is only known after
        // the last triangle, so reserve its position without a second parse.
        tWriter.writeCharacters(QStringLiteral(""));
        tMetadataOffset = tOutput.size();
      }
      if (tTriangle && !tHasPaint)
      {
        // One inherited leaf. Add explicit paint only to edited faces.
        if (aEdits.contains(tLeaf + 1))
        {
          tWriter.writeAttribute(tPaintKey, paint("0", aProject, aMap, aEdits, tLeaf,tFormat,tExtended));
          tChanged = true;
        }
        else
          ++tLeaf;
      }
    }
    else if (aMap && !tReader.hasError())
    {
      tWriter.writeCurrentToken(tReader);
    }
  }
  require(!tReader.hasError() && !tWriter.hasError(),
          "Model XML error: " + tReader.errorString());
  if (tChanged && (tVersionSeen || tExtended || !aEdits.isEmpty()))
  {
    require(tMetadataOffset >= 0,"Missing model root.");
    tOutput.insert(tMetadataOffset,tExtended
        ? "<metadata name=\"slic3rpe:MmPaintingVersion\">2</metadata>"
        : "<metadata name=\"slic3rpe:MmPaintingVersion\">1</metadata>");
  }
  return tChanged ? tOutput : aData;
}

/** Remap object, volume and feature overrides, preserving zero/inherit. */
QByteArray assignments(const QByteArray &aData, Project &aProject, const Mapping *aMap)
{
  QDomDocument tDoc;
  require(!aData.contains("<!DOCTYPE") && tDoc.setContent(aData), "Invalid model configuration.");
  QDomNodeList tNodes = tDoc.elementsByTagName("metadata");
  bool tChanged = false;
  for (int i = 0; i < tNodes.size(); ++i)
  {
    QDomElement tNode = tNodes.at(i).toElement();
    QString tKey = tNode.attribute("key");
    if (tKey == "extruder" || tKey.endsWith("_extruder"))
    {
      bool tOk = false;
      int tOld = tNode.attribute("value").toInt(&tOk);
      require(tOk, "Invalid extruder assignment.");
      int tNew = translate(tOld, aProject, aMap);
      if (!aMap && tOld)
      {
        const QString tParent = tNode.parentNode().toElement().tagName();
        if (tKey != "extruder")
          aProject.featureTools.insert(tOld);
        else if (tParent == "volume" || tNode.attribute("type") == "volume")
          aProject.volumeTools.insert(tOld);
        else
          aProject.objectTools.insert(tOld);
      }
      if (tOld != tNew)
      {
        tNode.setAttribute("value", tNew);
        tChanged = true;
      }
    }
  }
  return tChanged ? tDoc.toByteArray() : aData;
}

/** Keep blank slots in place. Prusa lists may contain quoted empty strings.
 * Use RGB for the opaque previews even when the file supplies an RGBA suffix. */
Palette readPalette(const QString &aValue)
{
  Palette tColors;
  const QStringList tList = aValue.split(';');
  for (int i = 0; i < tList.size(); ++i)
  {
    QString tText = tList.at(i).trimmed();
    if (tText.size() >= 2 && tText.startsWith('"') && tText.endsWith('"'))
      tText = tText.mid(1,tText.size()-2).trimmed();
    if (tText.size() == 9 && tText.startsWith('#') && QColor(tText).isValid())
      tText.truncate(7);
    const QColor tColor(tText);
    if (tColor.isValid())
      tColors.insert(i+1,tColor);
  }
  return tColors;
}

/** Read both lists independently so line order cannot affect the displayed swatches. */
QByteArray settings(const QByteArray &aData, Project &aProject, const Mapping *aMap,
                    const Palette *aRack, bool aMixing)
{
  QStringList tLines = QString::fromUtf8(aData).split('\n');
  const QRegularExpression tPattern("^(\\s*;?\\s*([a-z_]+)\\s*=\\s*)(.*)$");
  QStringList tHex;
  if (aRack)
    for (int i = 1; i <= aRack->size(); ++i)
      tHex << aRack->value(i).name().toUpper();
  bool tNozzles = false;
  bool tFound = false;
  for (QString &tLine : tLines)
  {
    QRegularExpressionMatch tMatch = tPattern.match(tLine);
    QString tKey = tMatch.captured(2);
    QString tValue = tMatch.captured(3).trimmed();
    if (tKey == "printer_settings_id")
      aProject.printerId = tValue;
    else if (tKey == "printer_model")
      aProject.printerModel = tValue;
    else if (tKey == "printer_variant")
      aProject.printerVariant = tValue;
    else if (tKey == "filament_colour" || tKey == "extruder_colour")
    {
      tFound |= tKey == "filament_colour";
      if (tKey == "extruder_colour")
        aProject.extruderColors = readPalette(tValue);
      else
        aProject.filamentColors = readPalette(tValue);
      if (aRack)
        tLine = tMatch.captured(1) + tHex.join(';');
    }
    else if (aMixing && aRack && tKey == "nozzle_diameter")
    {
      QStringList tSizes = tValue.split(',');
      if (tValue.isEmpty())
        tSizes[0] = "0.4";
      while (tSizes.size() < aRack->size())
        tSizes.append(tSizes.first());
      tLine = tMatch.captured(1) + tSizes.mid(0,aRack->size()).join(',');
      tNozzles = true;
    }
    else if (QStringList{"perimeter_extruder", "infill_extruder", "solid_infill_extruder",
                         "support_material_extruder", "support_material_interface_extruder",
                         "wipe_tower_extruder", "extruder"}
                 .contains(tKey))
    {
      bool tOk = false;
      int tOld = tValue.toInt(&tOk);
      if (tOk && tOld > 0)
      {
        int tNew = translate(tOld, aProject, aMap);
        aProject.featureTools.insert(tOld);
        if (aMap)
          tLine = tMatch.captured(1) + QString::number(tNew);
      }
    }
  }
  if (aRack && aMixing && !tNozzles)
  {
    QStringList tSizes;
    for (int i = 0; i < aRack->size(); ++i)
      tSizes << "0.4";
    tLines << "; nozzle_diameter = " + tSizes.join(',') << "";
  }
  if (aRack && !tFound)
    tLines << "; filament_colour = " + tHex.join(';') << "";
  return aRack ? tLines.join("\n").toUtf8() : aData;
}

/** Verify the saved identity independently of the original project. */
void verifyPrinter(const Project &aSaved, const QString &aTarget)
{
  if (aTarget.isEmpty())
    return;
  const QJsonObject tMachine = PrinterTarget::settings(aTarget);
  require(aSaved.printerId == aTarget &&
          aSaved.printerModel == tMachine.value("printer_model").toString() &&
          aSaved.printerVariant == tMachine.value("printer_variant").toString(),
          "Target printer verification failed.");
}

/** Keep replacement buffers alive until libzip has finished writing the copy. */
Project process(const QString &aPath, const Mapping *aMap = nullptr,
                const Palette *aRack = nullptr, bool aPreview = false,
                const PartEdits &aEdits = PartEdits(), LoadProgress *aProgress = nullptr,
                int aPlate = 0, const QJsonArray &aMixes = QJsonArray(),
                const QString &aTarget = QString())
{
  const QString tMixPath = "Metadata/Prusa_Slicer_full_spectrum.json";
  QByteArray tRecipes;
  Project tProject;
  QList<QByteArray> tBuffers;
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
  ArchiveProgress tArchive;
#endif
  std::unique_ptr<zip_t, decltype(&zip_discard)> tZip(
      zip_open(aPath.toUtf8().constData(), aMap ? 0 : ZIP_RDONLY, nullptr), zip_discard);
  require(bool(tZip), "Cannot open this 3MF as a ZIP archive.");
  if (aPreview && !aMap && StudioImport::read(tZip.get(), tProject, aProgress, aPlate))
  {
    if (tProject.needsPlate())
      return tProject;
    assignments(tProject.convertedParts, tProject, nullptr);
    ProgressRange tPreview(aProgress, 35, 98);
    tProject.scene.read(tProject.convertedModel, tProject.convertedParts, &tPreview);
    require(tProject.scene.warning.isEmpty(),
            "Cannot convert 3MF geometry or paint. " + tProject.scene.warning);
    tProject.paintTools = tProject.scene.paintedTools;
    tProject.used.unite(tProject.paintTools);
    return tProject;
  }
  bool tModel = false;
  QByteArray tMeshData, tConfigData;
  int tMeshes = 0;
  Project tSettings;
  QSet<QString> tNames;
  qint64 tBudget = 1024LL * 1024 * 1024;
  qint64 tTotal = 0, tRead = 0;
  // Inspect headers first so decompression progress is weighted by bytes.
  for (zip_int64_t i = 0; i < zip_get_num_entries(tZip.get(), 0); ++i)
  {
    zip_stat_t tInfo;
    require(zip_stat_index(tZip.get(), i, 0, &tInfo) == 0, "Unreadable ZIP entry.");
    const QString tName = QString::fromUtf8(tInfo.name).toLower();
    const bool tMesh = tName.endsWith(".model");
    if (tMesh)
      ++tMeshes;
    if (!aMixes.isEmpty() && tName == "[content_types].xml")
      require(tInfo.size <= 1024 * 1024,"Oversized content type manifest.");
    if (tName == tMixPath.toLower())
      require(tInfo.size <= 1024 * 1024,"Oversized ColorMix configuration.");
    if (tMesh || tName == tMixPath.toLower() || tName == "metadata/slic3r_pe.config" ||
        tName == "metadata/slic3r_pe_model.config")
    {
      require(tInfo.size <= quint64(tBudget - tTotal),
              "Model and configuration data exceed 1 GiB.");
      tTotal += tInfo.size;
    }
  }
  const bool tSinglePreview = aPreview && tMeshes == 1 && !aMap;
  ProgressRange tPass(aProgress, 0, aMap ? 80 : (tSinglePreview ? 100 : 97));
  for (zip_int64_t i = 0; i < zip_get_num_entries(tZip.get(), 0); ++i)
  {
    zip_stat_t tStat;
    require(zip_stat_index(tZip.get(), i, 0, &tStat) == 0, "Unreadable ZIP entry.");
    QString tName = QString::fromUtf8(tStat.name).toLower();
    require(!tNames.contains(tName), "Duplicate archive entry: " + tName);
    tNames.insert(tName);
    bool tMesh = tName.endsWith(".model");
    bool tConfig = tName == "metadata/slic3r_pe.config";
    bool tParts = tName == "metadata/slic3r_pe_model.config";
    require(!tName.endsWith(".gcode") && !tName.startsWith("_xmlsignatures/"),
            "Use an unsigned, unsliced project.");
    if (aMap && tName == tMixPath.toLower())
    {
      require(zip_delete(tZip.get(),i) == 0,"Cannot replace ColorMix data.");
      continue;
    }
    const bool tManifest = !aMixes.isEmpty() && tName == "[content_types].xml";
    if (!tManifest && !tMesh && !tConfig && !tParts && tName != tMixPath.toLower())
      continue;

    QByteArray tData(int(tStat.size), Qt::Uninitialized);
    std::unique_ptr<zip_file_t, decltype(&zip_fclose)> tFile(zip_fopen_index(tZip.get(), i, 0),
                                                             zip_fclose);
    require(bool(tFile), "Cannot open " + tName);
    int tOffset = 0;
    while (tOffset < tData.size())
    {
      const zip_int64_t tChunk = zip_fread(tFile.get(), tData.data() + tOffset,
                                           qMin<qint64>(1024 * 1024, tData.size() - tOffset));
      require(tChunk > 0, "Read error: " + tName);
      tOffset += int(tChunk);
      tRead += tChunk;
      if (aProgress)
        tPass.report(5 + int(20 * tRead / tTotal), QStringLiteral("Unpacking the 3MF archive"));
    }
    char tEnd;
    require(zip_fread(tFile.get(), &tEnd, 1) == 0, "Read error: " + tName);
    require(zip_fclose(tFile.release()) == 0, "Cannot finish reading " + tName);
    QByteArray tNew;
    if (tMesh)
    {
      tModel = true;
      if (tSinglePreview)
        tMeshData = tData;
      else
      {
        // Weight multiple mesh entries by their uncompressed byte counts.
        const qint64 tBytes = qMax<qint64>(1, tTotal);
        ProgressRange tEntry(&tPass, 25 + int(75 * (tRead - tData.size()) / tBytes),
                             25 + int(75 * tRead / tBytes));
        tEntry.report(0, aMap ? QStringLiteral("Remapping tools and painted triangles")
                              : QStringLiteral("Checking tool assignments"));
        tNew = model(tData, tProject, aMap, aEdits, aProgress ? &tEntry : nullptr);
      }
    }
    else if (tParts)
    {
      if (aPreview)
        tConfigData = tData;
      tNew = assignments(tData, tProject, aMap);
    }
    else if (tManifest)
    {
      QDomDocument tDoc;
      require(!tData.contains("<!DOCTYPE") && tDoc.setContent(tData),"Invalid content type manifest.");
      QDomElement tRoot = tDoc.documentElement();
      bool tFound = false;
      for (QDomElement tItem = tRoot.firstChildElement(); !tItem.isNull();
           tItem = tItem.nextSiblingElement())
        tFound |= tItem.attribute("Extension").toLower() == "json" ||
                  tItem.attribute("PartName").toLower() == "/" + tMixPath.toLower();
      tNew = tData;
      if (!tFound)
      {
        const QString tPrefix = tRoot.tagName().contains(':') ? tRoot.tagName().section(':',0,0) : QString();
        QDomElement tDefault = tDoc.createElement(tPrefix.isEmpty() ? "Default" : tPrefix+":Default");
        tDefault.setAttribute("Extension","json");
        tDefault.setAttribute("ContentType","application/json");
        tRoot.appendChild(tDefault);
        tNew = tDoc.toByteArray(-1);
      }
    }
    else if (!tConfig)
      tRecipes = tData;
    else
    {
      tNew = settings(tData, tSettings, aMap, aRack, !aMixes.isEmpty());
      if (aRack)
        tNew = PrinterTarget::apply(tNew,aTarget,*aRack);
    }

    if (aMap && tNew != tData)
    {
      tBuffers.append(tNew);
      zip_source_t *tSource = zip_source_buffer(tZip.get(), tNew.constData(), tNew.size(), 0);
      require(tSource != nullptr, "Cannot allocate ZIP data.");
      if (zip_file_replace(tZip.get(), i, tSource, 0) < 0)
      {
        zip_source_free(tSource);
        throw std::runtime_error("Cannot replace archive entry.");
      }
    }
  }
  if (tSinglePreview)
  {
    // Decode paint alongside geometry. If the preview cannot represent a
    // project, retain the original validation and metadata-only workflow.
    if (aProgress)
      aProgress->report(25, QStringLiteral("Reading vertices and painted triangles"));
    tProject.scene.read(tMeshData, tConfigData, aProgress);
    if (tProject.scene.warning.isEmpty())
    {
      tProject.paintTools = tProject.scene.paintedTools;
      tProject.used.unite(tProject.paintTools);
    }
    else
    {
      ProgressRange tFallback(aProgress, 0, 97);
      model(tMeshData, tProject, nullptr, aEdits, aProgress ? &tFallback : nullptr);
    }
  }
  else if (aPreview)
    tProject.scene.warning = "Multiple model files are unsupported in preview";
  require(
      tModel && !tProject.used.isEmpty(),
      "No supported tool assignments. Open a PrusaSlicer project with MMU paint or part tools.");
  tProject.printerId = tSettings.printerId;
  tProject.printerModel = tSettings.printerModel;
  tProject.printerVariant = tSettings.printerVariant;
  tProject.featureTools.unite(tSettings.featureTools);
  tProject.extruderColors = tSettings.extruderColors;
  tProject.filamentColors = tSettings.filamentColors;
  tProject.colors = tProject.filamentColors;
  for (Palette::const_iterator tIt = tProject.extruderColors.constBegin();
       tIt != tProject.extruderColors.constEnd(); ++tIt)
    tProject.colors.insert(tIt.key(),tIt.value());
  if (!aMap && tNames.contains(tMixPath.toLower()))
    ColorMix::decode(tProject,tRecipes);
  if (aMap && (!aMixes.isEmpty() || !aTarget.isEmpty()))
  {
    QMap<QString,QByteArray> tNew;
    if (!aMixes.isEmpty())
      tNew[tMixPath] = QJsonDocument(ColorMix::encode(*aRack,aMixes)).toJson(QJsonDocument::Compact);
    if (!tNames.contains("metadata/slic3r_pe.config"))
      tNew["Metadata/Slic3r_PE.config"] = PrinterTarget::apply(settings({},tSettings,aMap,aRack,true),aTarget,*aRack);
    for (const QString &tPath : tNew.keys())
    {
      tBuffers.append(tNew.value(tPath));
      zip_source_t *tSource = zip_source_buffer(tZip.get(),tBuffers.last().constData(),
                                                tBuffers.last().size(),0);
      require(tSource != nullptr, "Cannot allocate project metadata.");
      if (zip_file_add(tZip.get(),tPath.toUtf8().constData(),tSource,0) < 0)
      {
        zip_source_free(tSource);
        throw std::runtime_error("Cannot write project metadata.");
      }
    }
  }
  tProject.used.unite(tSettings.used);
  if (aMap)
  {
    if (aProgress)
    {
      aProgress->report(80, QStringLiteral("Compressing the mapped archive"));
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
      tArchive.sink = aProgress;
      zip_register_progress_callback_with_state(tZip.get(), .01, &ArchiveProgress::update,
                                                nullptr, &tArchive);
#endif
    }
    const int tResult = zip_close(tZip.get());
    if (tResult == 0)
      tZip.release();
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
    if (tArchive.failure)
      std::rethrow_exception(tArchive.failure);
#endif
    require(tResult == 0, "Could not finalize ZIP copy.");
  }
  return tProject;
}
} // namespace
/** Preserve the original file palette for inspection and author-color restore. */
Palette Project::previewColors() const
{
  Palette tResult = colors;
  for (Palette::const_iterator tIt = suggestedColors.constBegin(); tIt != suggestedColors.constEnd(); ++tIt)
    tResult.insert(tIt.key(),tIt.value());
  return tResult;
}

Project Project::load(const QString &aPath, LoadProgress *aProgress, int aPlate)
{
  if (aProgress)
    aProgress->report(0, QStringLiteral("Checking the project file"));
  QByteArray tHash = fingerprint(aPath, aProgress);
  ProgressRange tOpening(aProgress, 0, 100);
  Project tResult =
      process(aPath, nullptr, nullptr, true, PartEdits(), aProgress ? &tOpening : nullptr, aPlate);
  require(aPlate <= 0 || tResult.plate == aPlate, "Requested build plate is unavailable.");
  if (aProgress && !tResult.needsPlate())
    aProgress->report(98, QStringLiteral("Preparing the preview"));
  // A file may contain tool assignments without a palette. Base suggestions
  // on the tool ID so a given spool looks the same on every build plate.
  if (tResult.needsConversion())
  {
    static const QRgb tDefaults[] = {0xff167fdb,0xffff7626,0xff25be89,0xffac65ed,
                                     0xffffce35,0xffe34468,0xff24c9d1,0xffe6e7ed};
    for (int tId : tResult.used)
      if (tId > 0 && !tResult.colors.value(tId).isValid())
        tResult.suggestedColors[tId] = tId <= 8 ? QColor::fromRgb(tDefaults[tId-1])
            : QColor::fromHsv(((tId%360)*137)%360,185,231).toRgb();
  }
  tResult.path = QFileInfo(aPath).absoluteFilePath();
  tResult.digest = tHash;
  return tResult;
}
QString Project::suggestedName() const
{
  QFileInfo tInfo(path);
  const QString tSuffix = multiplePlates && plate ? QString("_plate%1").arg(plate) : QString();
  return tInfo.dir().filePath(tInfo.completeBaseName() + tSuffix + "_mapped.3mf");
}
void Project::save(const QString &aOutput, const Mapping &aMap, const Palette &aRack,
                   const PartEdits &aEdits, LoadProgress *aProgress,
                   const QJsonArray &aMixes) const
{
  require(outputTarget.isEmpty() || PrinterTarget::count(outputTarget) == aRack.size(),
          "Printer target and tool count differ.");
  require(ColorMix::valid(aMixes,aRack.size()),"Invalid ColorMix components or destination count.");
  const int tCount = aRack.size() + aMixes.size();
  require(!needsPlate(), "Choose a plate before saving.");
  require(!path.isEmpty() && QFileInfo(aOutput) != QFileInfo(path),
          "Select a different filename to preserve the input.");
  require(!aRack.isEmpty() && aRack.size() <= MaxTools, "Invalid printer tool count.");
  QSet<int> tExpected;
  for (int i : used)
  {
    require(aMap.value(i) >= 1 && aMap.value(i) <= tCount, "Select a destination for every tool.");
    tExpected.insert(aMap.value(i));
  }
  for (int i = 1; i <= aRack.size(); ++i)
    require(aRack.value(i).isValid(), "Set each printer color.");
  QTemporaryDir tDir;
  QString tCopy = tDir.filePath("copy.3mf");
  // Copy and fingerprint in one pass. No changes touch the original file.
  QFile tOriginal(path), tWorking(tCopy);
  require(tDir.isValid() && tOriginal.open(QIODevice::ReadOnly) &&
              tWorking.open(QIODevice::WriteOnly),
          "Cannot make temporary project copy.");
  QCryptographicHash tHash(QCryptographicHash::Sha256);
  const qint64 tSize = qMax<qint64>(1, tOriginal.size());
  while (!tOriginal.atEnd())
  {
    const QByteArray tChunk = tOriginal.read(1024 * 1024);
    require(!tChunk.isEmpty() && tWorking.write(tChunk) == tChunk.size(),
            "Cannot copy source project.");
    tHash.addData(tChunk);
    if (aProgress)
      aProgress->report(int(qMin<qint64>(5, 5 * tOriginal.pos() / tSize)),
                        QStringLiteral("Copying and checking the original"));
  }
  require(tOriginal.error() == QFile::NoError && tWorking.flush(), "Temporary copy failed.");
  tOriginal.close();
  tWorking.close();
  require(tHash.result() == digest, "The input changed. Reopen it before mapping.");
  for (int tTarget : aEdits)
    require(tTarget >= 1 && tTarget <= tCount, "Invalid part assignment.");
  ProgressRange tMapping(aProgress, 5, 70);
  if (needsConversion())
  {
    Project tValidation;
    ProgressRange tPaint(&tMapping, 0, 80);
    const QByteArray tModel = model(convertedModel, tValidation, &aMap, aEdits, &tPaint);
    const QByteArray tParts = assignments(convertedParts, tValidation, &aMap);
    StudioImport::write(tCopy, tModel, tParts, aRack, &tMapping, aMixes, outputTarget);
  }
  else
    process(tCopy, &aMap, &aRack, false, aEdits, aProgress ? &tMapping : nullptr, 0, aMixes, outputTarget);
  ProgressRange tVerification(aProgress, 70, 93,
                              QStringLiteral("Verifying mapped tools and parts"));
  tVerification.report(0);
  const QJsonArray tExpectedMixes = ColorMix::encode(aRack,aMixes).value("virtual_extruders").toArray();
  if (aEdits.isEmpty() && !needsConversion())
  {
    const Project tResult = process(tCopy, nullptr, nullptr, false, PartEdits(), &tVerification);
    verifyPrinter(tResult,outputTarget);
    require(tResult.mixes == tExpectedMixes,"ColorMix verification failed.");
    require(tResult.used == tExpected,
            "Output tool verification failed.");
  }
  else
  {
    // Check every paint leaf, including surfaces outside the selected region.
    Project tResult = process(tCopy, nullptr, nullptr, true, PartEdits(), &tVerification);
    verifyPrinter(tResult,outputTarget);
    require(tResult.mixes == tExpectedMixes,"ColorMix verification failed.");
    require(!scene.faces.isEmpty() && scene.faces.size() == tResult.scene.faces.size(),
            "Saved part geometry could not be verified.");
    if (needsConversion())
    {
      require(tResult.colors.size() == tCount, "Converted slot count differs from profile.");
      for (int i : aRack.keys())
        require(tResult.colors.contains(i) && tResult.colors.value(i).rgb() == aRack.value(i).rgb(),
                "Converted filament color verification failed.");
    }
    int tEdited = 0;
    for (int i = 0; i < scene.faces.size(); ++i)
    {
      if (i % 8192 == 0)
        tVerification.report(98);
      const Face &f = scene.faces.at(i);
      if (needsConversion())
      {
        const Face &tSaved = tResult.scene.faces.at(i);
        require(f.a == tSaved.a && f.b == tSaved.b && f.c == tSaved.c,
                "Converted geometry differs from the preview.");
      }
      if (aEdits.contains(f.leaf))
        ++tEdited;
      require(tResult.scene.faces.at(i).tool == aEdits.value(f.leaf, aMap.value(f.tool)),
              "Saved part assignment differs from the preview.");
    }
    require(tEdited == aEdits.size(), "Part is missing or shares a mesh with another instance.");
  }
  QFile tIn(tCopy);
  QSaveFile tOut(aOutput);
  require(tIn.open(QIODevice::ReadOnly) && tOut.open(QIODevice::WriteOnly),
          "Cannot open output file.");
  const qint64 tOutputSize = qMax<qint64>(1, tIn.size());
  if (aProgress)
    aProgress->report(93, QStringLiteral("Writing the mapped 3MF"));
  while (!tIn.atEnd())
  {
    QByteArray tChunk = tIn.read(1024 * 1024);
    require(!tChunk.isEmpty() && tOut.write(tChunk) == tChunk.size(), "Copy failed.");
    if (aProgress)
      aProgress->report(93 + int(6 * tIn.pos() / tOutputSize),
                        QStringLiteral("Writing the mapped 3MF"));
  }
  // The last cancellation point precedes the atomic replacement.
  require(tIn.error() == QFile::NoError && tOut.commit(), "Could not commit output.");
}
namespace
{
double linear(double aChannel)
{
  return aChannel <= 0.04045 ? aChannel / 12.92 : std::pow((aChannel + 0.055) / 1.055, 2.4);
}
/** Convert sRGB to Oklab for perceptual color matching. */
struct Lab
{
  double l, a, b;
  explicit Lab(QColor aColor)
  {
    double r = linear(aColor.redF()), g = linear(aColor.greenF()), z = linear(aColor.blueF());
    double x = std::cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * z);
    double y = std::cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * z);
    double w = std::cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * z);
    l = .2104542553 * x + .793617785 * y - .0040720468 * w;
    a = 1.9779984951 * x - 2.428592205 * y + .4505937099 * w;
    b = .0259040371 * x + .7827717662 * y - .808675766 * w;
  }
  double distance(const Lab &t) const
  {
    return std::sqrt((l - t.l) * (l - t.l) + (a - t.a) * (a - t.a) + (b - t.b) * (b - t.b));
  }
};
} // namespace
/** High source numbers are independent of physical printer positions. */
int Project::nearestTool(const QColor &aColor, const Palette &aRack)
{
  int tTool = 0;
  double tBest = 1e10;
  if (aColor.isValid())
  {
    const Lab tSource(aColor);
    for (int i = 1; i <= aRack.size(); ++i)
    {
      if (!aRack.value(i).isValid())
        continue;
      const double tDistance = tSource.distance(Lab(aRack.value(i)));
      if (tDistance < tBest)
      {
        tBest = tDistance;
        tTool = i;
      }
    }
  }
  return tTool;
}

/** With more sources than spools the same destination may be reused.
 * Otherwise retain the original minimum-cost one-to-one assignment. */
Mapping Project::match(const Palette &aSource, const Palette &aRack)
{
  require(!aRack.isEmpty() && aRack.size() <= MaxDestinations, "Invalid printer tool count.");
  if (aSource.size() > aRack.size())
  {
    Mapping tShared;
    for (int i : aSource.keys())
    {
      const int tTarget = nearestTool(aSource.value(i), aRack);
      require(tTarget > 0, QString("Set the color for source %1 before matching.").arg(i));
      tShared.insert(i, tTarget);
    }
    return tShared;
  }
  // Rectangular Hungarian assignment. Source IDs can be sparse. A dummy
  // column anchors each augmenting path. Avoid enumerating 2^N spool subsets.
  const QList<int> tSources = aSource.keys();
  QList<int> tTools;
  for (int j = 1; j <= aRack.size(); ++j)
    if (aRack.value(j).isValid())
      tTools.append(j);
  const int n = tSources.size();
  const int m = tTools.size();
  require(n <= m, "Not enough available tools.");
  QVector<QVector<double>> tCosts(n+1,QVector<double>(m+1));
  for (int i = 1; i <= n; ++i)
  {
    const int tSource = tSources.at(i-1);
    require(aSource.value(tSource).isValid(), "Click each unknown source color before matching.");
    const Lab tColor(aSource.value(tSource));
    for (int j = 1; j <= m; ++j)
    {
      const int tTool = tTools.at(j-1);
      tCosts[i][j] = tColor.distance(Lab(aRack.value(tTool))) + (tSource == tTool ? 0 : 1e-10);
    }
  }

  QVector<double> tRow(n+1), tColumn(m+1);
  QVector<int> tOwner(m+1), tPrevious(m+1);
  for (int i = 1; i <= n; ++i)
  {
    tOwner[0] = i;
    int tCurrent = 0;
    QVector<double> tSlack(m+1,1e10);
    QVector<bool> tVisited(m+1,false);
    do
    {
      tVisited[tCurrent] = true;
      const int tSource = tOwner.at(tCurrent);
      int tNext = 0;
      for (int j = 1; j <= m; ++j)
      {
        if (tVisited.at(j))
          continue;
        const double tGap = tCosts.at(tSource).at(j) - tRow.at(tSource) - tColumn.at(j);
        if (tGap < tSlack.at(j))
        {
          tSlack[j] = tGap;
          tPrevious[j] = tCurrent;
        }
        if (tSlack.at(j) < tSlack.at(tNext))
          tNext = j;
      }
      const double tDelta = tSlack.at(tNext);
      for (int j = 0; j <= m; ++j)
      {
        if (tVisited.at(j))
        {
          tRow[tOwner.at(j)] += tDelta;
          tColumn[j] -= tDelta;
        }
        else
          tSlack[j] -= tDelta;
      }
      tCurrent = tNext;
    } while (tOwner.at(tCurrent));
    do
    {
      const int tPrior = tPrevious.at(tCurrent);
      tOwner[tCurrent] = tOwner.at(tPrior);
      tCurrent = tPrior;
    } while (tCurrent);
  }
  Mapping tResult;
  for (int j = 1; j <= m; ++j)
    if (tOwner.at(j))
      tResult[tSources.at(tOwner.at(j)-1)] = tTools.at(j-1);
  return tResult;
}

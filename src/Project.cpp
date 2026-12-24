// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Project.cpp */

#include "Validation.hpp"
#include "ColorMix.hpp"
#include "PaintCodec.hpp"
#include "PrinterTarget.hpp"
#include "StudioImport.hpp"
#include "Project.hpp"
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

namespace ColorMapper
{
using Validation::require;
namespace
{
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
      {
         mParent->report(mFirst + (mLast - mFirst) * mHighWater / 100, mStage.isEmpty() ? aStage : mStage);
      }
   }
};

#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
/** A C callback must never unwind through libzip. Propagate cancellation
 * after zip_close, while the new archive is still a temporary copy. */
struct ArchiveProgress
{
   LoadProgress *mSink = nullptr;
   std::exception_ptr mFailure;
   static void update(zip_t *, double aFraction, void *aData) noexcept
   {
      ArchiveProgress &tState = *static_cast<ArchiveProgress *>(aData);
      if (!tState.mFailure)
      {
         try
         {
            tState.mSink->report(80 + int(20 * aFraction), QStringLiteral("Compressing the mapped archive"));
         }
         catch (...)
         {
            tState.mFailure = std::current_exception();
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
      {
         aProgress->report(int(qMin<qint64>(5, 5 * tFile.pos() / tSize)), QStringLiteral("Checking the project file"));
      }
   }
   require(tFile.error() == QFileDevice::NoError, "Cannot read the project.");
   return tHash.result();
}

/** State zero inherits the base assignment. Never feed a mapped state back into the map. */
int translate(int aId, Project &aProject, const Mapping *aMap)
{
   if (aId < 0)
   {
      throw std::runtime_error(QString("Invalid source tool %1.").arg(aId).toStdString());
   }
   if (aId)
   {
      aProject.mUsed.insert(aId);
      require(!aMap || aMap->contains(aId), "Incomplete tool mapping.");
   }
   return aMap && aId ? aMap->value(aId) : aId;
}

/** PrusaSlicer TriangleSelector stores the root in the rightmost hex digit.
 * Each split consumes one pending node and introduces splitSides + 1 children.
 * Copy split orientation unchanged and replace only the leaf states. */
QString paint(const QString &aText, Project &aProject, const Mapping *aMap, const PartEdits &aEdits, int &aLeaf,
              PaintCodec::Format aFormat, bool &aExtended)
{
   static const QString tDigits = QStringLiteral("0123456789ABCDEF");
   const QString tInput = aText.toUpper();
   QString tResult;
   int tPending = 1;
   for (int tI = tInput.size() - 1; tI >= 0; --tI)
   {
      int tCode = tDigits.indexOf(tInput.at(tI));
      require(tPending > 0 && tCode >= 0, "Malformed triangle paint.");
      int tSides = tCode & 3;
      if (tSides)
      {
         tPending += tSides;
         if (aMap)
         {
            tResult += tInput.at(tI);
         }
      }
      else
      {
         --tPending;
         int tCursor = tI;
         int tId = PaintCodec::leaf(tCode, tInput, tCursor, aFormat);
         tI = tCursor;
         // Overrides already contain physical tool IDs. Never remap them twice.
         ++aLeaf;
         if (!aMap && tId)
         {
            aProject.mPaintTools.insert(tId);
         }
         tId = translate(tId, aProject, aMap);
         // Verification needs the decoded tool IDs, but no output paint stream.
         if (!aMap)
         {
            continue;
         }
         tId = aEdits.value(aLeaf, tId);
         PaintCodec::append(tResult, tId, aExtended);
      }
   }
   require(tPending == 0, "Incomplete split triangle paint.");
   std::reverse(tResult.begin(), tResult.end());
   return tResult;
}

/** Stream the mesh without constructing a DOM for millions of vertices.
 * Preserve original qualified names, including extension namespace declarations. */
QByteArray model(const QByteArray &aData, Project &aProject, const Mapping *aMap, const PartEdits &aEdits,
                 LoadProgress *aProgress = nullptr)
{
   QXmlStreamReader tReader(aData);
   tReader.setNamespaceProcessing(false);
   QByteArray tOutput;
   if (aMap)
   {
      tOutput.reserve(aData.size());
   }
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
      {
         aProgress->report(25 + int(qMin<qint64>(75, 75 * tReader.characterOffset() / qMax<qint64>(1, aData.size()))),
                           aMap ? QStringLiteral("Remapping tools and painted triangles")
                                : QStringLiteral("Checking tool assignments"));
      }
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
         {
            tWriter.writeStartElement(tReader.qualifiedName().toString());
         }
         const bool tTriangle = tReader.qualifiedName() == QLatin1String("triangle") ||
                                tReader.qualifiedName().endsWith(QLatin1String(":triangle"));
         static const QString tPaintKey = QStringLiteral("slic3rpe:mmu_segmentation");
         if (!aEdits.isEmpty() &&
             (tReader.qualifiedName() == QLatin1String("model") ||
              tReader.qualifiedName().endsWith(QLatin1String(":model"))) &&
             !tAttrs.hasAttribute("xmlns:slic3rpe"))
         {
            tWriter.writeAttribute("xmlns:slic3rpe", "http://schemas.slic3r.org/3mf/2017/06");
         }
         bool tHasPaint = false;
         for (const QXmlStreamAttribute &tAttr : tAttrs)
         {
            require(tAttr.qualifiedName() != QLatin1String("paint_color"),
                    "Convert this slicer's paint to PrusaSlicer format first.");
            if (!aMap && (!tTriangle || tAttr.qualifiedName() != tPaintKey))
            {
               continue;
            }
            QString tKey = tAttr.qualifiedName().toString();
            QString tValue = tAttr.value().toString();
            if (tTriangle && tKey == tPaintKey)
            {
               tHasPaint = true;
               QString tNew =
                   paint(tValue.isEmpty() ? QString("0") : tValue, aProject, aMap, aEdits, tLeaf, tFormat, tExtended);
               tChanged |= aMap && tNew != tValue;
               tValue = tNew;
            }
            if (aMap)
            {
               tWriter.writeAttribute(tKey, tValue);
            }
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
               tWriter.writeAttribute(tPaintKey, paint("0", aProject, aMap, aEdits, tLeaf, tFormat, tExtended));
               tChanged = true;
            }
            else
            {
               ++tLeaf;
            }
         }
      }
      else if (aMap && !tReader.hasError())
      {
         tWriter.writeCurrentToken(tReader);
      }
   }
   require(!tReader.hasError() && !tWriter.hasError(), "Model XML error: " + tReader.errorString());
   if (tChanged && (tVersionSeen || tExtended || !aEdits.isEmpty()))
   {
      require(tMetadataOffset >= 0, "Missing model root.");
      tOutput.insert(tMetadataOffset, tExtended ? "<metadata name=\"slic3rpe:MmPaintingVersion\">2</metadata>"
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
   for (int tI = 0; tI < tNodes.size(); ++tI)
   {
      QDomElement tNode = tNodes.at(tI).toElement();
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
            {
               aProject.mFeatureTools.insert(tOld);
            }
            else if (tParent == "volume" || tNode.attribute("type") == "volume")
            {
               aProject.mVolumeTools.insert(tOld);
            }
            else
            {
               aProject.mObjectTools.insert(tOld);
            }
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
   for (int tI = 0; tI < tList.size(); ++tI)
   {
      QString tText = tList.at(tI).trimmed();
      if (tText.size() >= 2 && tText.startsWith('"') && tText.endsWith('"'))
      {
         tText = tText.mid(1, tText.size() - 2).trimmed();
      }
      if (tText.size() == 9 && tText.startsWith('#') && QColor(tText).isValid())
      {
         tText.truncate(7);
      }
      const QColor tColor(tText);
      if (tColor.isValid())
      {
         tColors.insert(tI + 1, tColor);
      }
   }
   return tColors;
}

/** Read both lists independently so line order cannot affect the displayed swatches. */
QByteArray settings(const QByteArray &aData, Project &aProject, const Mapping *aMap, const Palette *aRack, bool aMixing)
{
   QStringList tLines = QString::fromUtf8(aData).split('\n');
   const QRegularExpression tPattern("^(\\s*;?\\s*([a-z_]+)\\s*=\\s*)(.*)$");
   QStringList tHex;
   if (aRack)
   {
      for (int tI = 1; tI <= aRack->size(); ++tI)
      {
         tHex << aRack->value(tI).name().toUpper();
      }
   }
   bool tNozzles = false;
   bool tFound = false;
   for (QString &tLine : tLines)
   {
      QRegularExpressionMatch tMatch = tPattern.match(tLine);
      QString tKey = tMatch.captured(2);
      QString tValue = tMatch.captured(3).trimmed();
      aProject.mOptics.read(tKey, tValue);
      if (tKey == "printer_settings_id")
      {
         aProject.mPrinterId = tValue;
      }
      else if (tKey == "printer_model")
      {
         aProject.mPrinterModel = tValue;
      }
      else if (tKey == "printer_variant")
      {
         aProject.mPrinterVariant = tValue;
      }
      else if (tKey == "filament_colour" || tKey == "extruder_colour")
      {
         tFound |= tKey == "filament_colour";
         if (tKey == "extruder_colour")
         {
            aProject.mExtruderColors = readPalette(tValue);
         }
         else
         {
            aProject.mFilamentColors = readPalette(tValue);
         }
         if (aRack)
         {
            tLine = tMatch.captured(1) + tHex.join(';');
         }
      }
      else if (aMixing && aRack && tKey == "nozzle_diameter")
      {
         QStringList tSizes = tValue.split(',');
         if (tValue.isEmpty())
         {
            tSizes[0] = "0.4";
         }
         while (tSizes.size() < aRack->size())
         {
            tSizes.append(tSizes.first());
         }
         tLine = tMatch.captured(1) + tSizes.mid(0, aRack->size()).join(',');
         tNozzles = true;
      }
      else if (QStringList{"perimeter_extruder", "infill_extruder", "solid_infill_extruder",
                           "support_material_extruder", "support_material_interface_extruder", "wipe_tower_extruder",
                           "extruder"}
                   .contains(tKey))
      {
         bool tOk = false;
         int tOld = tValue.toInt(&tOk);
         if (tOk && tOld > 0)
         {
            int tNew = translate(tOld, aProject, aMap);
            aProject.mFeatureTools.insert(tOld);
            if (aMap)
            {
               tLine = tMatch.captured(1) + QString::number(tNew);
            }
         }
      }
   }
   if (aRack && aMixing && !tNozzles)
   {
      QStringList tSizes;
      for (int tI = 0; tI < aRack->size(); ++tI)
      {
         tSizes << "0.4";
      }
      tLines << "; nozzle_diameter = " + tSizes.join(',') << "";
   }
   if (aRack && !tFound)
   {
      tLines << "; filament_colour = " + tHex.join(';') << "";
   }
   return aRack ? tLines.join("\n").toUtf8() : aData;
}

/** Verify the saved identity independently of the original project. */
void verifyPrinter(const Project &aSaved, const QString &aTarget)
{
   if (aTarget.isEmpty())
   {
      return;
   }
   const QJsonObject tMachine = PrinterTarget::settings(aTarget);
   require(aSaved.mPrinterId == aTarget && aSaved.mPrinterModel == tMachine.value("printer_model").toString() &&
               aSaved.mPrinterVariant == tMachine.value("printer_variant").toString(),
           "Target printer verification failed.");
}

/** Keep replacement buffers alive until libzip has finished writing the copy. */
Project process(const QString &aPath, const Mapping *aMap = nullptr, const Palette *aRack = nullptr,
                bool aPreview = false, const PartEdits &aEdits = PartEdits(), LoadProgress *aProgress = nullptr,
                int aPlate = 0, const QJsonArray &aMixes = QJsonArray(), const QString &aTarget = QString(),
                const OpticalWeights &aWeights = OpticalWeights())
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
      {
         return tProject;
      }
      assignments(tProject.mConvertedParts, tProject, nullptr);
      ProgressRange tPreview(aProgress, 35, 98);
      tProject.mScene.read(tProject.mConvertedModel, tProject.mConvertedParts, &tPreview);
      require(tProject.mScene.mWarning.isEmpty(), "Cannot convert 3MF geometry or paint. " + tProject.mScene.mWarning);
      tProject.mPaintTools = tProject.mScene.mPaintedTools;
      tProject.mUsed.unite(tProject.mPaintTools);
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
   for (zip_int64_t tI = 0; tI < zip_get_num_entries(tZip.get(), 0); ++tI)
   {
      zip_stat_t tInfo;
      require(zip_stat_index(tZip.get(), tI, 0, &tInfo) == 0, "Unreadable ZIP entry.");
      const QString tName = QString::fromUtf8(tInfo.name).toLower();
      const bool tMesh = tName.endsWith(".model");
      if (tMesh)
      {
         ++tMeshes;
      }
      if (!aMixes.isEmpty() && tName == "[content_types].xml")
      {
         require(tInfo.size <= 1024 * 1024, "Oversized content type manifest.");
      }
      if (tName == tMixPath.toLower())
      {
         require(tInfo.size <= 1024 * 1024, "Oversized ColorMix configuration.");
      }
      if (tMesh || tName == tMixPath.toLower() || tName == "metadata/slic3r_pe.config" ||
          tName == "metadata/slic3r_pe_model.config")
      {
         require(tInfo.size <= quint64(tBudget - tTotal), "Model and configuration data exceed 1 GiB.");
         tTotal += tInfo.size;
      }
   }
   const bool tSinglePreview = aPreview && tMeshes == 1 && !aMap;
   ProgressRange tPass(aProgress, 0, aMap ? 80 : (tSinglePreview ? 100 : 97));
   for (zip_int64_t tI = 0; tI < zip_get_num_entries(tZip.get(), 0); ++tI)
   {
      zip_stat_t tStat;
      require(zip_stat_index(tZip.get(), tI, 0, &tStat) == 0, "Unreadable ZIP entry.");
      QString tName = QString::fromUtf8(tStat.name).toLower();
      require(!tNames.contains(tName), "Duplicate archive entry: " + tName);
      tNames.insert(tName);
      bool tMesh = tName.endsWith(".model");
      bool tConfig = tName == "metadata/slic3r_pe.config";
      bool tParts = tName == "metadata/slic3r_pe_model.config";
      require(!tName.endsWith(".gcode") && !tName.startsWith("_xmlsignatures/"), "Use an unsigned, unsliced project.");
      if (aMap && tName == tMixPath.toLower())
      {
         require(zip_delete(tZip.get(), tI) == 0, "Cannot replace ColorMix data.");
         continue;
      }
      const bool tManifest = !aMixes.isEmpty() && tName == "[content_types].xml";
      if (!tManifest && !tMesh && !tConfig && !tParts && tName != tMixPath.toLower())
      {
         continue;
      }

      QByteArray tData(int(tStat.size), Qt::Uninitialized);
      std::unique_ptr<zip_file_t, decltype(&zip_fclose)> tFile(zip_fopen_index(tZip.get(), tI, 0), zip_fclose);
      require(bool(tFile), "Cannot open " + tName);
      int tOffset = 0;
      while (tOffset < tData.size())
      {
         const zip_int64_t tChunk =
             zip_fread(tFile.get(), tData.data() + tOffset, qMin<qint64>(1024 * 1024, tData.size() - tOffset));
         require(tChunk > 0, "Read error: " + tName);
         tOffset += int(tChunk);
         tRead += tChunk;
         if (aProgress)
         {
            tPass.report(5 + int(20 * tRead / tTotal), QStringLiteral("Unpacking the 3MF archive"));
         }
      }
      char tEnd;
      require(zip_fread(tFile.get(), &tEnd, 1) == 0, "Read error: " + tName);
      require(zip_fclose(tFile.release()) == 0, "Cannot finish reading " + tName);
      QByteArray tNew;
      if (tMesh)
      {
         tModel = true;
         if (tSinglePreview)
         {
            tMeshData = tData;
         }
         else
         {
            // Weight multiple mesh entries by their uncompressed byte counts.
            const qint64 tBytes = qMax<qint64>(1, tTotal);
            ProgressRange tEntry(&tPass, 25 + int(75 * (tRead - tData.size()) / tBytes), 25 + int(75 * tRead / tBytes));
            tEntry.report(0, aMap ? QStringLiteral("Remapping tools and painted triangles")
                                  : QStringLiteral("Checking tool assignments"));
            tNew = model(tData, tProject, aMap, aEdits, aProgress ? &tEntry : nullptr);
         }
      }
      else if (tParts)
      {
         if (aPreview)
         {
            tConfigData = tData;
         }
         tNew = assignments(tData, tProject, aMap);
      }
      else if (tManifest)
      {
         QDomDocument tDoc;
         require(!tData.contains("<!DOCTYPE") && tDoc.setContent(tData), "Invalid content type manifest.");
         QDomElement tRoot = tDoc.documentElement();
         bool tFound = false;
         for (QDomElement tItem = tRoot.firstChildElement(); !tItem.isNull(); tItem = tItem.nextSiblingElement())
         {
            tFound |= tItem.attribute("Extension").toLower() == "json" ||
                      tItem.attribute("PartName").toLower() == "/" + tMixPath.toLower();
         }
         tNew = tData;
         if (!tFound)
         {
            const QString tPrefix = tRoot.tagName().contains(':') ? tRoot.tagName().section(':', 0, 0) : QString();
            QDomElement tDefault = tDoc.createElement(tPrefix.isEmpty() ? "Default" : tPrefix + ":Default");
            tDefault.setAttribute("Extension", "json");
            tDefault.setAttribute("ContentType", "application/json");
            tRoot.appendChild(tDefault);
            tNew = tDoc.toByteArray(-1);
         }
      }
      else if (!tConfig)
      {
         tRecipes = tData;
      }
      else
      {
         tNew = settings(tData, tSettings, aMap, aRack, !aMixes.isEmpty());
         if (aRack)
         {
            tNew = PrinterTarget::apply(tNew, aTarget, *aRack);
         }
      }

      if (aMap && tNew != tData)
      {
         tBuffers.append(tNew);
         zip_source_t *tSource = zip_source_buffer(tZip.get(), tNew.constData(), tNew.size(), 0);
         require(tSource != nullptr, "Cannot allocate ZIP data.");
         if (zip_file_replace(tZip.get(), tI, tSource, 0) < 0)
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
      {
         aProgress->report(25, QStringLiteral("Reading vertices and painted triangles"));
      }
      tProject.mScene.read(tMeshData, tConfigData, aProgress);
      if (tProject.mScene.mWarning.isEmpty())
      {
         tProject.mPaintTools = tProject.mScene.mPaintedTools;
         tProject.mUsed.unite(tProject.mPaintTools);
      }
      else
      {
         ProgressRange tFallback(aProgress, 0, 97);
         model(tMeshData, tProject, nullptr, aEdits, aProgress ? &tFallback : nullptr);
      }
   }
   else if (aPreview)
   {
      tProject.mScene.mWarning = "Multiple model files are unsupported in preview";
   }
   require(tModel && !tProject.mUsed.isEmpty(),
           "No supported tool assignments. Open a PrusaSlicer project with MMU paint or part tools.");
   tProject.mPrinterId = tSettings.mPrinterId;
   tProject.mPrinterModel = tSettings.mPrinterModel;
   tProject.mPrinterVariant = tSettings.mPrinterVariant;
   tProject.mFeatureTools.unite(tSettings.mFeatureTools);
   tProject.mExtruderColors = tSettings.mExtruderColors;
   tProject.mFilamentColors = tSettings.mFilamentColors;
   tProject.mColors = tProject.mFilamentColors;
   for (Palette::const_iterator tIt = tProject.mExtruderColors.constBegin(); tIt != tProject.mExtruderColors.constEnd();
        ++tIt)
   {
      tProject.mColors.insert(tIt.key(), tIt.value());
   }
   tProject.mOptics = tSettings.mOptics;
   tProject.mOptics.mColors = tProject.mColors;
   if (!aMap && tNames.contains(tMixPath.toLower()))
   {
      ColorMix::decode(tProject, tRecipes);
   }
   if (aMap && (!aMixes.isEmpty() || !aTarget.isEmpty()))
   {
      QMap<QString, QByteArray> tNew;
      if (!aMixes.isEmpty())
      {
         tNew[tMixPath] = QJsonDocument(ColorMix::encode(*aRack, aMixes, aWeights)).toJson(QJsonDocument::Compact);
      }
      if (!tNames.contains("metadata/slic3r_pe.config"))
      {
         tNew["Metadata/Slic3r_PE.config"] =
             PrinterTarget::apply(settings({}, tSettings, aMap, aRack, true), aTarget, *aRack);
      }
      for (const QString &tPath : tNew.keys())
      {
         tBuffers.append(tNew.value(tPath));
         zip_source_t *tSource = zip_source_buffer(tZip.get(), tBuffers.last().constData(), tBuffers.last().size(), 0);
         require(tSource != nullptr, "Cannot allocate project metadata.");
         if (zip_file_add(tZip.get(), tPath.toUtf8().constData(), tSource, 0) < 0)
         {
            zip_source_free(tSource);
            throw std::runtime_error("Cannot write project metadata.");
         }
      }
   }
   tProject.mUsed.unite(tSettings.mUsed);
   if (aMap)
   {
      if (aProgress)
      {
         aProgress->report(80, QStringLiteral("Compressing the mapped archive"));
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
         tArchive.mSink = aProgress;
         zip_register_progress_callback_with_state(tZip.get(), .01, &ArchiveProgress::update, nullptr, &tArchive);
#endif
      }
      const int tResult = zip_close(tZip.get());
      if (tResult == 0)
      {
         tZip.release();
      }
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
      if (tArchive.mFailure)
      {
         std::rethrow_exception(tArchive.mFailure);
      }
#endif
      require(tResult == 0, "Could not finalize ZIP copy.");
   }
   return tProject;
}
} // namespace
/** Preserve the original file palette for inspection and author-color restore. */
Palette Project::previewColors() const
{
   Palette tResult = mColors;
   for (Palette::const_iterator tIt = mSuggestedColors.constBegin(); tIt != mSuggestedColors.constEnd(); ++tIt)
   {
      tResult.insert(tIt.key(), tIt.value());
   }
   return tResult;
}

Project Project::load(const QString &aPath, LoadProgress *aProgress, int aPlate)
{
   if (aProgress)
   {
      aProgress->report(0, QStringLiteral("Checking the project file"));
   }
   QByteArray tHash = fingerprint(aPath, aProgress);
   ProgressRange tOpening(aProgress, 0, 100);
   Project tResult = process(aPath, nullptr, nullptr, true, PartEdits(), aProgress ? &tOpening : nullptr, aPlate);
   require(aPlate <= 0 || tResult.mPlate == aPlate, "Requested build plate is unavailable.");
   if (aProgress && !tResult.needsPlate())
   {
      aProgress->report(98, QStringLiteral("Preparing the preview"));
   }
   // A file may contain tool assignments without a palette. Base suggestions
   // on the tool ID so a given spool looks the same on every build plate.
   if (tResult.needsConversion())
   {
      static const QRgb tDefaults[] = {0xff167fdb, 0xffff7626, 0xff25be89, 0xffac65ed,
                                       0xffffce35, 0xffe34468, 0xff24c9d1, 0xffe6e7ed};
      for (int tId : tResult.mUsed)
      {
         if (tId > 0 && !tResult.mColors.value(tId).isValid())
         {
            tResult.mSuggestedColors[tId] = tId <= 8 ? QColor::fromRgb(tDefaults[tId - 1])
                                                     : QColor::fromHsv(((tId % 360) * 137) % 360, 185, 231).toRgb();
         }
      }
   }
   tResult.mPath = QFileInfo(aPath).absoluteFilePath();
   tResult.mDigest = tHash;
   return tResult;
}
QString Project::suggestedName() const
{
   QFileInfo tInfo(mPath);
   const QString tSuffix = mMultiplePlates && mPlate ? QString("_plate%1").arg(mPlate) : QString();
   return tInfo.dir().filePath(tInfo.completeBaseName() + tSuffix + "_mapped.3mf");
}
void Project::save(const QString &aOutput, const Mapping &aMap, const Palette &aRack, const PartEdits &aEdits,
                   LoadProgress *aProgress, const QJsonArray &aMixes) const
{
   require(mOutputTarget.isEmpty() || PrinterTarget::count(mOutputTarget) == aRack.size(),
           "Printer target and tool count differ.");
   require(ColorMix::valid(aMixes, aRack.size()), "Invalid ColorMix components or destination count.");
   const int tCount = aRack.size() + aMixes.size();
   require(!needsPlate(), "Choose a plate before saving.");
   require(!mPath.isEmpty() && QFileInfo(aOutput) != QFileInfo(mPath),
           "Select a different filename to preserve the input.");
   require(!aRack.isEmpty() && aRack.size() <= MaxTools, "Invalid printer tool count.");
   QSet<int> tExpected;
   for (int tI : mUsed)
   {
      require(aMap.value(tI) >= 1 && aMap.value(tI) <= tCount, "Select a destination for every tool.");
      tExpected.insert(aMap.value(tI));
   }
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      require(aRack.value(tI).isValid(), "Set each printer color.");
   }
   QTemporaryDir tDir;
   QString tCopy = tDir.filePath("copy.3mf");
   // Copy and fingerprint in one pass. No changes touch the original file.
   QFile tOriginal(mPath), tWorking(tCopy);
   require(tDir.isValid() && tOriginal.open(QIODevice::ReadOnly) && tWorking.open(QIODevice::WriteOnly),
           "Cannot make temporary project copy.");
   QCryptographicHash tHash(QCryptographicHash::Sha256);
   const qint64 tSize = qMax<qint64>(1, tOriginal.size());
   while (!tOriginal.atEnd())
   {
      const QByteArray tChunk = tOriginal.read(1024 * 1024);
      require(!tChunk.isEmpty() && tWorking.write(tChunk) == tChunk.size(), "Cannot copy source project.");
      tHash.addData(tChunk);
      if (aProgress)
      {
         aProgress->report(int(qMin<qint64>(5, 5 * tOriginal.pos() / tSize)),
                           QStringLiteral("Copying and checking the original"));
      }
   }
   require(tOriginal.error() == QFile::NoError && tWorking.flush(), "Temporary copy failed.");
   tOriginal.close();
   tWorking.close();
   require(tHash.result() == mDigest, "The input changed. Reopen it before mapping.");
   for (int tTarget : aEdits)
   {
      require(tTarget >= 1 && tTarget <= tCount, "Invalid part assignment.");
   }
   ProgressRange tMapping(aProgress, 5, 70);
   if (needsConversion())
   {
      Project tValidation;
      ProgressRange tPaint(&tMapping, 0, 80);
      const QByteArray tModel = model(mConvertedModel, tValidation, &aMap, aEdits, &tPaint);
      const QByteArray tParts = assignments(mConvertedParts, tValidation, &aMap);
      StudioImport::write(tCopy, tModel, tParts, aRack, &tMapping, aMixes, mOutputTarget, mOutputWeights);
   }
   else
   {
      process(tCopy, &aMap, &aRack, false, aEdits, aProgress ? &tMapping : nullptr, 0, aMixes, mOutputTarget,
              mOutputWeights);
   }
   ProgressRange tVerification(aProgress, 70, 93, QStringLiteral("Verifying mapped tools and parts"));
   tVerification.report(0);
   const QJsonArray tExpectedMixes =
       ColorMix::encode(aRack, aMixes, mOutputWeights).value("virtual_extruders").toArray();
   if (aEdits.isEmpty() && !needsConversion())
   {
      const Project tResult = process(tCopy, nullptr, nullptr, false, PartEdits(), &tVerification);
      verifyPrinter(tResult, mOutputTarget);
      require(tResult.mMixes == tExpectedMixes, "ColorMix verification failed.");
      require(tResult.mUsed == tExpected, "Output tool verification failed.");
   }
   else
   {
      // Check every paint leaf, including surfaces outside the selected region.
      Project tResult = process(tCopy, nullptr, nullptr, true, PartEdits(), &tVerification);
      verifyPrinter(tResult, mOutputTarget);
      require(tResult.mMixes == tExpectedMixes, "ColorMix verification failed.");
      require(!mScene.mFaces.isEmpty() && mScene.mFaces.size() == tResult.mScene.mFaces.size(),
              "Saved part geometry could not be verified.");
      if (needsConversion())
      {
         require(tResult.mColors.size() == tCount, "Converted slot count differs from profile.");
         for (int tI : aRack.keys())
         {
            require(tResult.mColors.contains(tI) && tResult.mColors.value(tI).rgb() == aRack.value(tI).rgb(),
                    "Converted filament color verification failed.");
         }
      }
      int tEdited = 0;
      for (int tI = 0; tI < mScene.mFaces.size(); ++tI)
      {
         if (tI % 8192 == 0)
         {
            tVerification.report(98);
         }
         const Face &tF = mScene.mFaces.at(tI);
         if (needsConversion())
         {
            const Face &tSaved = tResult.mScene.mFaces.at(tI);
            require(tF.mA == tSaved.mA && tF.mB == tSaved.mB && tF.mC == tSaved.mC,
                    "Converted geometry differs from the preview.");
         }
         if (aEdits.contains(tF.mLeaf))
         {
            ++tEdited;
         }
         require(tResult.mScene.mFaces.at(tI).mTool == aEdits.value(tF.mLeaf, aMap.value(tF.mTool)),
                 "Saved part assignment differs from the preview.");
      }
      require(tEdited == aEdits.size(), "Part is missing or shares a mesh with another instance.");
   }
   QFile tIn(tCopy);
   QSaveFile tOut(aOutput);
   require(tIn.open(QIODevice::ReadOnly) && tOut.open(QIODevice::WriteOnly), "Cannot open output file.");
   const qint64 tOutputSize = qMax<qint64>(1, tIn.size());
   if (aProgress)
   {
      aProgress->report(93, QStringLiteral("Writing the mapped 3MF"));
   }
   while (!tIn.atEnd())
   {
      QByteArray tChunk = tIn.read(1024 * 1024);
      require(!tChunk.isEmpty() && tOut.write(tChunk) == tChunk.size(), "Copy failed.");
      if (aProgress)
      {
         aProgress->report(93 + int(6 * tIn.pos() / tOutputSize), QStringLiteral("Writing the mapped 3MF"));
      }
   }
   // The last cancellation point precedes the atomic replacement.
   require(tIn.error() == QFile::NoError && tOut.commit(), "Could not commit output.");
}
bool Project::needsPlate() const
{
   return !mPlate && mPlates.size() > 1;
}

bool Project::isStudio() const
{
   return mFormat == Studio;
}

bool Project::needsConversion() const
{
   return !mConvertedModel.isEmpty();
}
} // namespace ColorMapper

// UNCLASSIFIED

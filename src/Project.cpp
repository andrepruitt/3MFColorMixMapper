// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Project.cpp
 * @brief Load, remap and verify printable projects.
 * @date 2026-12-25
 *
 * @details Start at Project::load or Project::save. Both pass through process(). A null mapping
 *    collects source IDs without changing the archive. With a mapping, ArchivePass works on a private
 *    copy and keeps replacement data alive until libzip has finished with it. For native projects,
 *    follow model() for painted faces, assignments() for parts and settings() for slicer options. For
 *    other slicers, see StudioImport.cpp and StudioExport.cpp. The last step in either save path
 *    reopens the result before commitCopy replaces the destination.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "Validation.hpp"
#include "BedPlacement.hpp"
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
//------------------------------------------------------------------------------
/**
 * @brief Express a nested pass as a fraction of the enclosing file operation.
 *
 * @details Remember the greatest reported value to keep progress monotonic when a nested pass starts
 *    over.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class ProgressRange : public LoadProgress
{
   LoadProgress *mParent;
   int mFirst, mLast, mHighWater = 0;
   QString mStage;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Map a nested operation onto a fixed interval of its parent progress bar.
    *
    * @details Translate local progress into a bounded interval of the parent operation.
    *
    * @param aParent Optional enclosing progress receiver.
    * @param aFirst Starting percentage in the parent.
    * @param aLast Ending percentage in the parent.
    * @param aStage Optional label overriding messages from the nested pass.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   ProgressRange(LoadProgress *aParent, int aFirst, int aLast, const QString &aStage = QString())
       : mParent(aParent), mFirst(aFirst), mLast(aLast), mStage(aStage)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Forward OBJ sizing to the outer loader without changing progress.
    *
    * @details The receiver owns the interactive decision about OBJ dimensions.
    *
    * @param aSize Bounds and unit declaration from the OBJ.
    *
    * @return Uniform coordinate multiplier.
    */
   //------------------------------------------------------------------------------
   double objScale(const ObjSize &aSize) override
   {
      return mParent ? mParent->objScale(aSize) : 1;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Forward the highest percentage seen so a second mesh cannot move the bar backward.
    *
    * @details Map stage percentages into the parent interval before notifying the GUI.
    *
    * @param aPercent Completion percentage within the operation.
    * @param aStage Progress message shown by the user interface.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief A C callback must never unwind through libzip.
 *
 * @details Propagate cancellation after zip_close, while the new archive is still a temporary copy.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct ArchiveProgress
{
   LoadProgress *mSink = nullptr;
   std::exception_ptr mFailure;

   //------------------------------------------------------------------------------
   /**
    * @brief Capture callback failures for the C++ caller after zip_close returns.
    *
    * @details The C callback cannot propagate a C++ exception through libzip. Preserve it until
    *    control returns to C++.
    *
    * @param 1 Archive supplied by libzip, unused by this callback.
    * @param aFraction Compression progress from zero to one.
    * @param aData ArchiveProgress supplied when the callback was registered.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Identify the exact project bytes that later saves must verify.
 *
 * @details A file can change between opening and saving. Compare its contents independently of its
 *    name.
 *
 * @param aFile Local project filename.
 * @param aProgress Optional progress receiver.
 *
 * @return SHA-256 digest of the input archive.
 * @throws std::runtime_error If the input cannot be read.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief State zero inherits the base assignment.
 *
 * @details Never feed a mapped state back into the map. During inspection collect the source IDs.
 *    During export require every used tool to have a destination.
 *
 * @param aId Source tool ID in the original file.
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 *
 * @return Mapped destination, original ID during inspection, or zero for inheritance.
 * @throws std::runtime_error For negative IDs or missing assignments.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief PrusaSlicer TriangleSelector stores the root in the rightmost hex digit.
 *
 * @details Each split consumes one pending node and introduces splitSides + 1 children. Copy split
 *    orientation unchanged and replace only the leaf states. Keep leaf numbering in lockstep with
 *    Scene so a local edit still addresses the selected patch.
 *
 * @param aText Encoded paint tree with its root at the right.
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 * @param aEdits Overrides keyed by one-based XML paint leaf.
 * @param aLeaf Running leaf number shared by all triangles in this model.
 * @param aFormat Encoding used for leaf tool IDs.
 * @param aExtended Set when output requires version 2 painting.
 *
 * @return Rewritten paint tree, empty during inspection.
 * @throws std::runtime_error For malformed trees or invalid assignments.
 */
//------------------------------------------------------------------------------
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
         // Overrides are final destination IDs, including virtual tools. Apply them exactly once.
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
   // A remaining child count means the subdivision stream ended prematurely.
   require(tPending == 0, "Incomplete split triangle paint.");
   std::reverse(tResult.begin(), tResult.end());
   return tResult;
}

//------------------------------------------------------------------------------
/**
 * @brief Shared traversal state for a single stream of triangle paint records.
 *
 * @details The running leaf counter advances even on inherited triangles so later edited leaves still
 *    address the right surface.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct PaintPass
{
   Project &mProject;
   const Mapping *mMap;
   const PartEdits &mEdits;
   bool mChanged;
   PaintCodec::Format mFormat;
   bool mExtended;
   int mLeaf;
};

//------------------------------------------------------------------------------
/**
 * @brief Translate painted leaves and preserve the other XML attributes.
 *
 * @details Write unrelated XML attributes unchanged and route only the paint value through the codec.
 *
 * @param aAttributes Attributes of the open element.
 * @param aTriangle True when processing a triangle.
 * @param aKey Qualified XML name of the paint attribute.
 * @param aPaint Painting state shared across the mesh traversal.
 * @param aWriter XML output stream positioned inside the current element.
 *
 * @return True when this triangle had explicit paint.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
bool copyPaintAttributes(const QXmlStreamAttributes &aAttributes, bool aTriangle, const QString &aKey,
                         PaintPass &aPaint, QXmlStreamWriter &aWriter)
{
   bool tHasPaint = false;
   for (const QXmlStreamAttribute &tAttr : aAttributes)
   {
      require(tAttr.qualifiedName() != QLatin1String("paint_color"),
              "Convert this slicer's paint to PrusaSlicer format first.");
      if (!aPaint.mMap && (!aTriangle || tAttr.qualifiedName() != aKey))
      {
         continue;
      }
      QString tKey = tAttr.qualifiedName().toString();
      QString tValue = tAttr.value().toString();
      if (aTriangle && tKey == aKey)
      {
         tHasPaint = true;
         QString tNew = paint(tValue.isEmpty() ? QString("0") : tValue, aPaint.mProject, aPaint.mMap, aPaint.mEdits,
                              aPaint.mLeaf, aPaint.mFormat, aPaint.mExtended);
         aPaint.mChanged |= aPaint.mMap && tNew != tValue;
         tValue = tNew;
      }
      if (aPaint.mMap)
      {
         aWriter.writeAttribute(tKey, tValue);
      }
   }
   return tHasPaint;
}

//------------------------------------------------------------------------------
/**
 * @brief Count an inherited leaf or emit its explicit override.
 *
 * @details A triangle with inherited color still occupies one position in the leaf sequence.
 *
 * @param aPaint Painting state shared across the mesh traversal.
 * @param aWriter XML output stream positioned inside the current element.
 * @param aKey Qualified XML name of the paint attribute.
 *
 * @return None.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
void inheritedTriangle(PaintPass &aPaint, QXmlStreamWriter &aWriter, const QString &aKey)
{
   // One inherited leaf. Add explicit paint only to edited faces.
   if (aPaint.mEdits.contains(aPaint.mLeaf + 1))
   {
      aWriter.writeAttribute(aKey, paint("0", aPaint.mProject, aPaint.mMap, aPaint.mEdits, aPaint.mLeaf, aPaint.mFormat,
                                         aPaint.mExtended));
      aPaint.mChanged = true;
   }
   else
   {
      ++aPaint.mLeaf;
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Start a model element and declare the paint namespace for edited meshes.
 *
 * @details The writer preserves qualified element names, including namespaced triangle tags.
 *
 * @param aReader XML stream positioned at the current start element.
 * @param aWriter XML output stream positioned inside the current element.
 * @param aPaint Painting state shared across the mesh traversal.
 *
 * @return True for a triangle, with or without a namespace prefix.
 */
//------------------------------------------------------------------------------
bool beginModelElement(const QXmlStreamReader &aReader, QXmlStreamWriter &aWriter, const PaintPass &aPaint)
{
   if (aPaint.mMap)
   {
      aWriter.writeStartElement(aReader.qualifiedName().toString());
   }
   const bool tTriangle = aReader.qualifiedName() == QLatin1String("triangle") ||
                          aReader.qualifiedName().endsWith(QLatin1String(":triangle"));

   if (!aPaint.mEdits.isEmpty() &&
       (aReader.qualifiedName() == QLatin1String("model") ||
        aReader.qualifiedName().endsWith(QLatin1String(":model"))) &&
       !aReader.attributes().hasAttribute("xmlns:slic3rpe"))
   {
      aWriter.writeAttribute("xmlns:slic3rpe", "http://schemas.slic3r.org/3mf/2017/06");
   }
   return tTriangle;
}

//------------------------------------------------------------------------------
/**
 * @brief Insert the final painting version only when rewriting a changed mesh.
 *
 * @details The required paint version is known only after all triangles have been visited.
 *
 * @param aData Uncompressed archive member bytes.
 * @param aOutput Serialized model waiting for version metadata.
 * @param aPaint Painting state shared across the mesh traversal.
 * @param aVersionSeen True if the input declared a paint version.
 * @param aOffset Byte offset immediately after the root start tag.
 *
 * @return Rewritten XML if paint changed, otherwise the original bytes.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
QByteArray finishModel(const QByteArray &aData, QByteArray &aOutput, const PaintPass &aPaint, bool aVersionSeen,
                       int aOffset)
{
   if (aPaint.mChanged && (aVersionSeen || aPaint.mExtended || !aPaint.mEdits.isEmpty()))
   {
      require(aOffset >= 0, "Missing model root.");
      aOutput.insert(aOffset, aPaint.mExtended ? "<metadata name=\"slic3rpe:MmPaintingVersion\">2</metadata>"
                                               : "<metadata name=\"slic3rpe:MmPaintingVersion\">1</metadata>");
   }
   return aPaint.mChanged ? aOutput : aData;
}

//------------------------------------------------------------------------------
/**
 * @brief Stream the mesh without constructing a DOM for millions of vertices.
 *
 * @details Preserve original qualified names, including extension namespace declarations. One
 *    streaming pass handles paint and placement. Avoid materializing the full mesh as a DOM.
 *
 * @param aData Uncompressed archive member bytes.
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 * @param aEdits Overrides keyed by one-based XML paint leaf.
 * @param aProgress Optional progress receiver.
 * @param aBed Rigid shift of build items in model units.
 *
 * @return Original bytes during inspection or when unchanged, otherwise the remapped XML.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
QByteArray model(const QByteArray &aData, Project &aProject, const Mapping *aMap, const PartEdits &aEdits,
                 LoadProgress *aProgress = nullptr, const BedPlacement &aBed = BedPlacement())
{
   QXmlStreamReader tReader(aData);
   // Keep qualified attribute names intact when copying vendor extensions.
   tReader.setNamespaceProcessing(false);
   QByteArray tOutput;
   if (aMap)
   {
      tOutput.reserve(aData.size());
   }
   QXmlStreamWriter tWriter(&tOutput);
   PaintPass tPaint{aProject, aMap, aEdits, false, PaintCodec::Legacy, false, 0};
   // Defer the paint version decision until the complete mesh has been visited.
   bool tVersionSeen = false;
   int tMetadataOffset = -1;

   bool tBuild = false;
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
      // Restrict placement changes to build items. Nested component transforms are local to their parents.
      if (!aBed.mDelta.isNull() && (tReader.isStartElement() || tReader.isEndElement()) &&
          (tReader.qualifiedName() == QLatin1String("build") || tReader.qualifiedName().endsWith(QLatin1String(":build"))))
      {
         tBuild = tReader.isStartElement();
      }
      if (tReader.isStartElement())
      {
         QXmlStreamAttributes tAttrs = tReader.attributes();
         if (tBuild && (tReader.qualifiedName() == QLatin1String("item") ||
                        tReader.qualifiedName().endsWith(QLatin1String(":item"))))
         {
            aBed.translate(tAttrs);
            tPaint.mChanged = true;
         }
         if (tReader.name() == QLatin1String("metadata") &&
             tAttrs.value("name") == QLatin1String("slic3rpe:MmPaintingVersion"))
         {
            require(!tVersionSeen && !tPaint.mLeaf, "Duplicate or misplaced painting version.");
            tVersionSeen = true;
            tPaint.mFormat = PaintCodec::version(tReader.readElementText());
            continue;
         }
         const bool tTriangle = beginModelElement(tReader, tWriter, tPaint);
         static const QString tPaintKey = QStringLiteral("slic3rpe:mmu_segmentation");

         const bool tHasPaint = copyPaintAttributes(tAttrs, tTriangle, tPaintKey, tPaint, tWriter);
         if (aMap && tMetadataOffset < 0)
         {
            // Close the root start tag. The required version is only known after
            // the last triangle, so reserve its position without a second parse.
            tWriter.writeCharacters(QStringLiteral(""));
            tMetadataOffset = tOutput.size();
         }
         if (tTriangle && !tHasPaint)
         {
            inheritedTriangle(tPaint, tWriter, tPaintKey);
         }
      }
      else if (aMap && !tReader.hasError())
      {
         tWriter.writeCurrentToken(tReader);
      }
   }
   require(!tReader.hasError() && !tWriter.hasError(), "Model XML error: " + tReader.errorString());
   return finishModel(aData, tOutput, tPaint, tVersionSeen, tMetadataOffset);
}

//------------------------------------------------------------------------------
/**
 * @brief Remap object, volume and feature overrides, preserving zero/inherit.
 *
 * @details Object defaults, volume overrides and feature assignments can all contribute tool
 *    references.
 *
 * @param aData Uncompressed archive member bytes.
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 *
 * @return Original or rewritten object and volume configuration.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Keep blank slots in place.
 *
 * @details Prusa lists may contain quoted empty strings. Use RGB for the opaque previews even when the
 *    file supplies an RGBA suffix. Retain the original slot positions even when the project omits a
 *    color.
 *
 * @param aValue Slicer value before conversion.
 *
 * @return Valid colors keyed by their original one-based positions.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Extend or trim nozzle diameters to the physical rack size.
 *
 * @details The first diameter supplies additional slots when the destination rack is larger.
 *
 * @param aValue Slicer value before conversion.
 * @param aCount Number of physical slots.
 *
 * @return Comma-separated diameters for the requested number of tools.
 */
//------------------------------------------------------------------------------
QString nozzleList(const QString &aValue, int aCount)
{
   QStringList tSizes = aValue.split(',');
   if (aValue.isEmpty())
   {
      tSizes[0] = "0.4";
   }
   while (tSizes.size() < aCount)
   {
      tSizes.append(tSizes.first());
   }
   return tSizes.mid(0, aCount).join(',');
}

//------------------------------------------------------------------------------
/**
 * @brief Record and translate positive feature tool assignments.
 *
 * @details A zero tool can mean inheritance, so only positive assignments use the translation map.
 *
 * @param aLine Configuration line updated when rewriting.
 * @param aMatch Captures containing the setting prefix and old tool.
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 *
 * @return None.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
void mapFeature(QString &aLine, const QRegularExpressionMatch &aMatch, Project &aProject, const Mapping *aMap)
{
   bool tOk = false;
   int tOld = aMatch.captured(3).trimmed().toInt(&tOk);
   if (tOk && tOld > 0)
   {
      int tNew = translate(tOld, aProject, aMap);
      aProject.mFeatureTools.insert(tOld);
      if (aMap)
      {
         aLine = aMatch.captured(1) + QString::number(tNew);
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Supply omitted nozzle and filament lists for the output rack.
 *
 * @details Only synthesize fields the source did not provide.
 *
 * @param aLines Output configuration lines.
 * @param aHex Uppercase swatches in printer order.
 * @param aRack Physical slot colors indexed from one.
 * @param aMixing True when the output includes virtual tools.
 * @param aNozzles True if nozzle diameters were already emitted.
 * @param aFound True if the filament color list was present.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void appendMissingSettings(QStringList &aLines, const QStringList &aHex, const Palette *aRack, bool aMixing,
                           bool aNozzles, bool aFound)
{
   if (aRack && aMixing && !aNozzles)
   {
      QStringList tSizes;
      for (int tI = 0; tI < aRack->size(); ++tI)
      {
         tSizes << "0.4";
      }
      aLines << "; nozzle_diameter = " + tSizes.join(',') << "";
   }
   if (aRack && !aFound)
   {
      aLines << "; filament_colour = " + aHex.join(';') << "";
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Read both lists independently so line order cannot affect the displayed swatches.
 *
 * @details The same pass reads original metadata and optionally writes remapped values.
 *    Machine-specific overrides are applied later.
 *
 * @param aData Uncompressed archive member bytes.
 * @param aProject Project receiving extracted metadata and tool references.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 * @param aRack Physical slot colors indexed from one.
 * @param aMixing True when the output includes virtual tools.
 *
 * @return Configuration bytes for the requested rack, or unchanged input during inspection.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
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
   // Track existing fields so missing defaults can be added once after the scan.
   bool tNozzles = false;
   bool tFound = false;
   for (QString &tLine : tLines)
   {
      QRegularExpressionMatch tMatch = tPattern.match(tLine);
      QString tKey = tMatch.captured(2);
      QString tValue = tMatch.captured(3).trimmed();
      aProject.mOptics.read(tKey, tValue);
      if (tKey == "bed_shape" || tKey == "wipe_tower" || tKey.startsWith("wipe_tower_"))
      {
         aProject.mBedSettings.insert(tKey, tValue);
      }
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
         tLine = tMatch.captured(1) + nozzleList(tValue, aRack->size());
         tNozzles = true;
      }
      else if (QStringList{"perimeter_extruder", "infill_extruder", "solid_infill_extruder",
                           "support_material_extruder", "support_material_interface_extruder", "wipe_tower_extruder",
                           "extruder"}
                   .contains(tKey))
      {
         mapFeature(tLine, tMatch, aProject, aMap);
      }
   }
   // Supply missing palette and nozzle settings without duplicating existing keys.
   appendMissingSettings(tLines, tHex, aRack, aMixing, tNozzles, tFound);
   return aRack ? tLines.join("\n").toUtf8() : aData;
}

//------------------------------------------------------------------------------
/**
 * @brief Verify the saved identity independently of the original project.
 *
 * @details An empty selection means the writer was asked to keep the input machine.
 *
 * @param aSaved Project reopened from the temporary archive.
 * @param aTarget Export printer and nozzle preset ID, empty to retain the file setting.
 *
 * @return None.
 * @throws std::runtime_error If the exported machine identity differs from the requested preset.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Working state for one read or rewrite of the archive.
 *
 * @details Replacement buffers must outlive the borrowed pointers passed to libzip. Finalization is
 *    the last consumer of those buffers.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct ArchivePass
{
   //------------------------------------------------------------------------------
   /**
    * @brief Bind the options for a single archive operation.
    *
    * @details The archive borrows mapping and recipe state for the duration of one pass.
    *
    * @param aMap Source-to-destination lookup, null when only inspecting the archive.
    * @param aRack Physical slot colors indexed from one.
    * @param aPreview True to prepare geometry for the interactive view.
    * @param aEdits Overrides keyed by one-based XML paint leaf.
    * @param aProgress Optional progress receiver.
    * @param aMixes Virtual recipes in output slot order.
    * @param aTarget Export printer and nozzle preset ID, empty to retain the file setting.
    * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   ArchivePass(const Mapping *aMap, const Palette *aRack, bool aPreview, const PartEdits &aEdits,
               LoadProgress *aProgress, const QJsonArray &aMixes, const QString &aTarget,
               const OpticalWeights &aWeights)
       : mMap(aMap), mRack(aRack), mPreview(aPreview), mEdits(aEdits), mProgress(aProgress), mMixes(aMixes),
         mTarget(aTarget), mWeights(aWeights)
   {
   }
   const Mapping *mMap;
   const Palette *mRack;
   bool mPreview;
   const PartEdits &mEdits;
   LoadProgress *mProgress;
   const QJsonArray &mMixes;
   const QString &mTarget;
   const OpticalWeights &mWeights;
   const QString mMixPath = "Metadata/Prusa_Slicer_full_spectrum.json";
   BedPlacement mBed;
   QByteArray mRecipes;
   Project mProject;
   // libzip borrows these bytes until close or discard. Keep the buffers and
   // callback state above mZip so reverse destruction releases the archive first.
   QList<QByteArray> mBuffers;
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
   ArchiveProgress mArchive;
#endif

   std::unique_ptr<zip_t, decltype(&zip_discard)> mZip{nullptr, zip_discard};
   bool mModel = false;
   QByteArray mMeshData, mConfigData;
   int mMeshes = 0;
   Project mSettings;
   QSet<QString> mNames;
   qint64 mBudget = 1024LL * 1024 * 1024;
   qint64 mTotal = 0, mRead = 0;
   bool mSinglePreview = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Check entry sizes and compute the decompression budget.
    *
    * @details Read entry sizes before allocating or reporting byte-weighted progress.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   void inspect()
   {
      // Inspect headers first so decompression progress is weighted by bytes.
      for (zip_int64_t tI = 0; tI < zip_get_num_entries(mZip.get(), 0); ++tI)
      {
         zip_stat_t tInfo;
         require(zip_stat_index(mZip.get(), tI, 0, &tInfo) == 0, "Unreadable ZIP entry.");
         const QString tName = QString::fromUtf8(tInfo.name).toLower();
         const bool tMesh = tName.endsWith(".model");
         if (tMesh)
         {
            ++mMeshes;
         }
         if (!mMixes.isEmpty() && tName == "[content_types].xml")
         {
            require(tInfo.size <= 1024 * 1024, "Oversized content type manifest.");
         }
         if (tName == mMixPath.toLower())
         {
            require(tInfo.size <= 1024 * 1024, "Oversized ColorMix configuration.");
         }
         if (tMesh || tName == mMixPath.toLower() || tName == "metadata/slic3r_pe.config" ||
             tName == "metadata/slic3r_pe_model.config")
         {
            require(tInfo.size <= quint64(mBudget - mTotal), "Model and configuration data exceed 1 GiB.");
            mTotal += tInfo.size;
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Read one entry in bounded chunks and check its declared length.
    *
    * @details The ZIP entry is held only for this read. Check the actual payload against the
    *    advertised size.
    *
    * @param aIndex Index in the open ZIP archive.
    * @param aStat Validated header including expected byte length.
    * @param aName Lowercase archive member path.
    * @param aPass Progress range for archive traversal.
    *
    * @return Uncompressed member bytes.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   QByteArray unpack(zip_int64_t aIndex, const zip_stat_t &aStat, const QString &aName, ProgressRange &aPass)
   {
      QByteArray tData(int(aStat.size), Qt::Uninitialized);
      std::unique_ptr<zip_file_t, decltype(&zip_fclose)> tFile(zip_fopen_index(mZip.get(), aIndex, 0), zip_fclose);
      require(bool(tFile), "Cannot open " + aName);
      int tOffset = 0;
      while (tOffset < tData.size())
      {
         const zip_int64_t tChunk =
             zip_fread(tFile.get(), tData.data() + tOffset, qMin<qint64>(1024 * 1024, tData.size() - tOffset));
         require(tChunk > 0, "Read error: " + aName);
         tOffset += int(tChunk);
         mRead += tChunk;
         if (mProgress)
         {
            aPass.report(5 + int(20 * mRead / qMax<qint64>(1, mTotal)), QStringLiteral("Unpacking the 3MF archive"));
         }
      }
      char tEnd;
      require(zip_fread(tFile.get(), &tEnd, 1) == 0, "Read error: " + aName);
      require(zip_fclose(tFile.release()) == 0, "Cannot finish reading " + aName);
      return tData;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Declare the JSON content type when adding ColorMix data.
    *
    * @details Keep content types synchronized with the metadata that will be present when the ZIP
    *    closes.
    *
    * @param aData Uncompressed archive member bytes.
    *
    * @return Manifest XML with JSON declared, preserving input bytes if already declared.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   QByteArray manifest(const QByteArray &aData) const
   {
      QByteArray tNew;
      QDomDocument tDoc;
      require(!aData.contains("<!DOCTYPE") && tDoc.setContent(aData), "Invalid content type manifest.");
      QDomElement tRoot = tDoc.documentElement();
      bool tFound = false;
      for (QDomElement tItem = tRoot.firstChildElement(); !tItem.isNull(); tItem = tItem.nextSiblingElement())
      {
         tFound |= tItem.attribute("Extension").toLower() == "json" ||
                   tItem.attribute("PartName").toLower() == "/" + mMixPath.toLower();
      }
      tNew = aData;
      if (!tFound)
      {
         const QString tPrefix = tRoot.tagName().contains(':') ? tRoot.tagName().section(':', 0, 0) : QString();
         QDomElement tDefault = tDoc.createElement(tPrefix.isEmpty() ? "Default" : tPrefix + ":Default");
         tDefault.setAttribute("Extension", "json");
         tDefault.setAttribute("ContentType", "application/json");
         tRoot.appendChild(tDefault);
         tNew = tDoc.toByteArray(-1);
      }
      return tNew;
   }

   enum class Member
   {
      Mesh,
      Parts,
      Manifest,
      Settings,
      Tower,
      Recipes,
      Other
   };

   //------------------------------------------------------------------------------
   /**
    * @brief Classify members that participate in project conversion.
    *
    * @details Member names are normalized before dispatch so case differences do not change the
    *    parser.
    *
    * @param aName Lowercase archive member path.
    *
    * @return Processing route, or Other for a member to leave untouched.
    */
   //------------------------------------------------------------------------------
   Member classify(const QString &aName) const
   {
      if (aName.endsWith(".model"))
      {
         return Member::Mesh;
      }
      if (aName == "metadata/slic3r_pe_model.config")
      {
         return Member::Parts;
      }
      if (aName == "metadata/slic3r_pe.config")
      {
         return Member::Settings;
      }
      if (aName == "metadata/prusa_slicer_wipe_tower_information.xml")
      {
         return Member::Tower;
      }
      if (aName == mMixPath.toLower())
      {
         return Member::Recipes;
      }
      if (!mMixes.isEmpty() && aName == "[content_types].xml")
      {
         return Member::Manifest;
      }
      return Member::Other;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Route a supported archive member to its parser.
    *
    * @details Inspection can defer geometry until volume metadata arrives. Saving streams the
    *    replacement instead.
    *
    * @param aData Uncompressed archive member bytes.
    * @param aMember Processing route selected from the archive path.
    * @param aPass Progress range for archive traversal.
    *
    * @return Replacement bytes for a rewritten entry. Inspection may produce no bytes.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   QByteArray transform(const QByteArray &aData, Member aMember, ProgressRange &aPass)
   {
      QByteArray tNew;
      if (aMember == Member::Mesh)
      {
         mModel = true;
         if (mSinglePreview)
         {
            mMeshData = aData;
         }
         else
         {
            // Weight multiple mesh entries by their uncompressed byte counts.
            const qint64 tBytes = qMax<qint64>(1, mTotal);
            ProgressRange tEntry(&aPass, 25 + int(75 * (mRead - aData.size()) / tBytes), 25 + int(75 * mRead / tBytes));
            tEntry.report(0, mMap ? QStringLiteral("Remapping tools and painted triangles")
                                  : QStringLiteral("Checking tool assignments"));
            tNew = model(aData, mProject, mMap, mEdits, mProgress ? &tEntry : nullptr, mBed);
         }
      }
      else if (aMember == Member::Parts)
      {
         if (mPreview)
         {
            mConfigData = aData;
         }
         tNew = assignments(aData, mProject, mMap);
      }
      else if (aMember == Member::Manifest)
      {
         tNew = manifest(aData);
      }
      else if (aMember == Member::Tower)
      {
         tNew = mBed.towerXml(aData, mSettings);
      }
      else if (aMember == Member::Recipes)
      {
         mRecipes = aData;
      }
      else
      {
         tNew = settings(aData, mSettings, mMap, mRack, !mMixes.isEmpty());
         if (mRack)
         {
            tNew = PrinterTarget::apply(mBed.settings(tNew), mTarget, *mRack);
         }
      }
      return tNew;
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Validate one archive member and retain replacement bytes until close.
    *
    * @details Reject duplicate names before modification and retain replacement buffers until libzip
    *    releases them.
    *
    * @param aIndex Zero-based entry index.
    * @param aPass Progress range for archive traversal.
    *
    * @return None.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   void visit(zip_int64_t aIndex, ProgressRange &aPass)
   {
      zip_stat_t tStat;
      require(zip_stat_index(mZip.get(), aIndex, 0, &tStat) == 0, "Unreadable ZIP entry.");
      QString tName = QString::fromUtf8(tStat.name).toLower();
      require(!mNames.contains(tName), "Duplicate archive entry: " + tName);
      mNames.insert(tName);
      require(!tName.endsWith(".gcode") && !tName.startsWith("_xmlsignatures/"), "Use an unsigned, unsliced project.");
      const Member tMember = classify(tName);
      if (mMap && tMember == Member::Recipes)
      {
         require(zip_delete(mZip.get(), aIndex) == 0, "Cannot replace ColorMix data.");
         return;
      }
      if (tMember == Member::Other)
      {
         return;
      }
      const QByteArray tData = unpack(aIndex, tStat, tName, aPass);
      const QByteArray tNew = transform(tData, tMember, aPass);
      if (mMap && tNew != tData)
      {
         mBuffers.append(tNew);
         zip_source_t *tSource = zip_source_buffer(mZip.get(), tNew.constData(), tNew.size(), 0);
         require(tSource != nullptr, "Cannot allocate ZIP data.");
         if (zip_file_replace(mZip.get(), aIndex, tSource, 0) < 0)
         {
            zip_source_free(tSource);
            throw std::runtime_error("Cannot replace archive entry.");
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Build the single mesh preview with a metadata fallback.
    *
    * @details If geometry cannot be rendered, recover available assignments from metadata and paint.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   void preview()
   {
      if (mSinglePreview)
      {
         // Decode paint alongside geometry. If the preview cannot represent a
         // project, retain the original validation and metadata-only workflow.
         if (mProgress)
         {
            mProgress->report(25, QStringLiteral("Reading vertices and painted triangles"));
         }
         QXmlStreamReader tRoot(mMeshData);
         tRoot.setNamespaceProcessing(false);
         if (tRoot.readNextStartElement())
         {
            mSettings.mBedSettings["unit"] = tRoot.attributes().value("unit").toString();
         }
         mProject.mScene.read(mMeshData, mConfigData, mProgress);
         if (mProject.mScene.mWarning.isEmpty())
         {
            mProject.mPaintTools = mProject.mScene.mPaintedTools;
            mProject.mUsed.unite(mProject.mPaintTools);
         }
         else
         {
            ProgressRange tFallback(mProgress, 0, 97);
            model(mMeshData, mProject, nullptr, mEdits, mProgress ? &tFallback : nullptr);
         }
      }
      else if (mPreview)
      {
         mProject.mScene.mWarning = "Multiple model files are unsupported in preview";
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Merge project palettes and decode the original recipes.
    *
    * @details Combine the machine configuration and recipe list after all members have been visited.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   void applySettings()
   {
      require(mModel && !mProject.mUsed.isEmpty(),
              "No supported tool assignments. Open a PrusaSlicer project with MMU paint or part tools.");
      mProject.mBedSettings = mSettings.mBedSettings;
      mProject.mPrinterId = mSettings.mPrinterId;
      mProject.mPrinterModel = mSettings.mPrinterModel;
      mProject.mPrinterVariant = mSettings.mPrinterVariant;
      mProject.mFeatureTools.unite(mSettings.mFeatureTools);
      mProject.mExtruderColors = mSettings.mExtruderColors;
      mProject.mFilamentColors = mSettings.mFilamentColors;
      mProject.mColors = mProject.mFilamentColors;
      for (Palette::const_iterator tIt = mProject.mExtruderColors.constBegin();
           tIt != mProject.mExtruderColors.constEnd(); ++tIt)
      {
         mProject.mColors.insert(tIt.key(), tIt.value());
      }
      mProject.mOptics = mSettings.mOptics;
      mProject.mOptics.mColors = mProject.mColors;
      if (!mMap && mNames.contains(mMixPath.toLower()))
      {
         ColorMix::decode(mProject, mRecipes);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Add requested recipes and missing printer settings.
    *
    * @details A recipe member and a missing slicer configuration may need to be added together.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   void writeMetadata()
   {
      if (mMap && (!mMixes.isEmpty() || !mTarget.isEmpty() || mBed.mMode != WipeTowerMode::Automatic))
      {
         QMap<QString, QByteArray> tNew;
         if (!mMixes.isEmpty())
         {
            tNew[mMixPath] = QJsonDocument(ColorMix::encode(*mRack, mMixes, mWeights)).toJson(QJsonDocument::Compact);
         }
         if (!mNames.contains("metadata/slic3r_pe.config"))
         {
            tNew["Metadata/Slic3r_PE.config"] =
                PrinterTarget::apply(mBed.settings(settings({}, mSettings, mMap, mRack, true)), mTarget, *mRack);
         }
         for (const QString &tPath : tNew.keys())
         {
            mBuffers.append(tNew.value(tPath));
            zip_source_t *tSource =
                zip_source_buffer(mZip.get(), mBuffers.last().constData(), mBuffers.last().size(), 0);
            require(tSource != nullptr, "Cannot allocate project metadata.");
            if (zip_file_add(mZip.get(), tPath.toUtf8().constData(), tSource, 0) < 0)
            {
               zip_source_free(tSource);
               throw std::runtime_error("Cannot write project metadata.");
            }
         }
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Finish compression and propagate progress callback errors.
    *
    * @details Complete the ZIP write before handing the temporary file to the independent verification
    *    pass.
    *
    * @param None.
    *
    * @return None.
    * @throws std::runtime_error If libzip cannot finish the temporary copy.
    */
   //------------------------------------------------------------------------------
   void finalize()
   {
      if (mMap)
      {
         if (mProgress)
         {
            mProgress->report(80, QStringLiteral("Compressing the mapped archive"));
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
            mArchive.mSink = mProgress;
            zip_register_progress_callback_with_state(mZip.get(), .01, &ArchiveProgress::update, nullptr, &mArchive);
#endif
         }
         const int tResult = zip_close(mZip.get());
         if (tResult == 0)
         {
            mZip.release();
         }
#if LIBZIP_VERSION_MAJOR > 1 || (LIBZIP_VERSION_MAJOR == 1 && LIBZIP_VERSION_MINOR >= 3)
         if (mArchive.mFailure)
         {
            std::rethrow_exception(mArchive.mFailure);
         }
#endif
         require(tResult == 0, "Could not finalize ZIP copy.");
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Process converted or native project data in archive order.
    *
    * @details Choose conversion before native traversal so a foreign project cannot be interpreted as
    *    a partial Prusa archive.
    *
    * @param aPath Filesystem path of the working archive.
    * @param aPlate Build plate ID, negative for discovery or zero for the default.
    *
    * @return None.
    * @throws std::runtime_error If archive processing or validation fails.
    */
   //------------------------------------------------------------------------------
   void run(const QString &aPath, int aPlate)
   {
      const bool tObj = mPreview && !mMap && aPath.endsWith(".obj", Qt::CaseInsensitive);
      if (tObj)
      {
         StudioImport::readObj(aPath, mProject, mProgress);
      }
      else
      {
         mZip.reset(zip_open(aPath.toUtf8().constData(), mMap ? 0 : ZIP_RDONLY, nullptr));
         require(bool(mZip), "Cannot open this 3MF as a ZIP archive.");
      }
      // Let foreign formats produce their normalized model before entering the native ZIP traversal.
      if (tObj || (mPreview && !mMap && StudioImport::read(mZip.get(), mProject, mProgress, aPlate)))
      {
         if (mProject.needsPlate())
         {
            return;
         }
         assignments(mProject.mConvertedParts, mProject, nullptr);
         ProgressRange tPreview(mProgress, 35, 98);
         mProject.mScene.read(mProject.mConvertedModel, mProject.mConvertedParts, &tPreview);
         require(mProject.mScene.mWarning.isEmpty(),
                 "Cannot convert 3MF geometry or paint. " + mProject.mScene.mWarning);
         mProject.mPaintTools = mProject.mScene.mPaintedTools;
         mProject.mUsed.unite(mProject.mPaintTools);
         return;
      }
      inspect();
      // A single mesh can be decoded together with its volume settings once
      // both entries have arrived. ZIP member order is arbitrary.
      mSinglePreview = mPreview && mMeshes == 1 && !mMap;
      ProgressRange tPass(mProgress, 0, mMap ? 80 : (mSinglePreview ? 100 : 97));
      for (zip_int64_t tI = 0; tI < zip_get_num_entries(mZip.get(), 0); ++tI)
      {
         visit(tI, tPass);
      }
      preview();
      applySettings();
      writeMetadata();
      mProject.mUsed.unite(mSettings.mUsed);
      finalize();
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Inspect or rewrite a working archive while retaining replacement buffers through zip_close.
 *
 * @details Keep state private to this invocation. The returned project owns the resulting metadata.
 *
 * @param aPath Filesystem path of the working archive.
 * @param aMap Source-to-destination lookup, null when only inspecting the archive.
 * @param aRack Physical slot colors indexed from one.
 * @param aPreview True to prepare geometry for the interactive view.
 * @param aEdits Overrides keyed by one-based XML paint leaf.
 * @param aProgress Optional progress receiver.
 * @param aPlate Build plate ID, negative for discovery or zero for the default.
 * @param aMixes Virtual recipes in output slot order.
 * @param aTarget Export printer and nozzle preset ID, empty to retain the file setting.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 * @param aBed Placement shared by the model and the wipe tower records.
 *
 * @return Project populated from the input entries and their tool references.
 * @throws std::runtime_error If archive processing or validation fails.
 */
//------------------------------------------------------------------------------
Project process(const QString &aPath, const Mapping *aMap = nullptr, const Palette *aRack = nullptr,
                bool aPreview = false, const PartEdits &aEdits = PartEdits(), LoadProgress *aProgress = nullptr,
                int aPlate = 0, const QJsonArray &aMixes = QJsonArray(), const QString &aTarget = QString(),
                const OpticalWeights &aWeights = OpticalWeights(), const BedPlacement &aBed = BedPlacement())
{
   ArchivePass tPass(aMap, aRack, aPreview, aEdits, aProgress, aMixes, aTarget, aWeights);
   tPass.mBed = aBed;
   tPass.run(aPath, aPlate);
   return std::move(tPass.mProject);
}
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Preserve the original file palette for inspection and author-color restore.
 *
 * @details Use separate suggestions for missing swatches so the original palette remains inspectable.
 *
 * @param None.
 *
 * @return Palette used to display the loaded project.
 */
//------------------------------------------------------------------------------
Palette Project::previewColors() const
{
   Palette tResult = mColors;
   for (Palette::const_iterator tIt = mSuggestedColors.constBegin(); tIt != mSuggestedColors.constEnd(); ++tIt)
   {
      tResult.insert(tIt.key(), tIt.value());
   }
   return tResult;
}

//------------------------------------------------------------------------------
/**
 * @brief Open the project for preview or retrieve its plate inventory.
 *
 * @details Retain the input digest for later checks against external changes.
 *
 * @param aPath Input 3MF archive to open.
 * @param aProgress Optional progress receiver.
 * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
 *
 * @return Parsed project or plate inventory.
 * @throws std::runtime_error The archive is unreadable, unsupported or fails validation.
 */
//------------------------------------------------------------------------------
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

//------------------------------------------------------------------------------
/**
 * @brief Derive the Save As suggestion without creating a file.
 *
 * @details Keep the output beside the original while distinguishing the mapped copy.
 *
 * @param None.
 *
 * @return Output path derived from the source name with a mapped suffix.
 */
//------------------------------------------------------------------------------
QString Project::suggestedName() const
{
   QFileInfo tInfo(mPath);
   const QString tSuffix = mMultiplePlates && mPlate ? QString("_plate%1").arg(mPlate) : QString();
   return tInfo.dir().filePath(tInfo.completeBaseName() + tSuffix + "_mapped.3mf");
}

//------------------------------------------------------------------------------
/**
 * @brief Fingerprint the source while making the temporary copy.
 *
 * @details Compute the digest while copying so a changed source is detected before remapping.
 *
 * @param aDir Temporary directory holding the working file.
 * @param aCopy Path to the temporary 3MF working copy.
 * @param aPath Original project filename.
 * @param aDigest SHA-256 recorded at load time.
 * @param aProgress Optional progress receiver.
 *
 * @return None.
 * @throws std::runtime_error If copying fails or the input changed since opening.
 */
//------------------------------------------------------------------------------
static void copyOriginal(const QTemporaryDir &aDir, const QString &aCopy, const QString &aPath,
                         const QByteArray &aDigest, LoadProgress *aProgress)
{
   // Copy and fingerprint in one pass. No changes touch the original file.
   QFile tOriginal(aPath), tWorking(aCopy);
   require(aDir.isValid() && tOriginal.open(QIODevice::ReadOnly) && tWorking.open(QIODevice::WriteOnly),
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
   require(tHash.result() == aDigest, "The input changed. Reopen it before mapping.");
}

//------------------------------------------------------------------------------
/**
 * @brief Commit only after copying the verified archive.
 *
 * @details The destination is committed only after the temporary project passes validation.
 *
 * @param aCopy Path to the temporary 3MF working copy.
 * @param aOutput Destination filename selected in Save As.
 * @param aProgress Optional progress receiver.
 *
 * @return None.
 * @throws std::runtime_error If copying or atomic replacement fails.
 */
//------------------------------------------------------------------------------
static void commitCopy(const QString &aCopy, const QString &aOutput, LoadProgress *aProgress)
{
   QFile tIn(aCopy);
   // Stage the replacement separately until the complete write succeeds.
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

//------------------------------------------------------------------------------
/**
 * @brief Compare converted geometry and every saved paint assignment.
 *
 * @details Account for the expected bed offset before comparing converted faces and their assigned
 *    tools.
 *
 * @param aOriginal Original project supplying the preview geometry.
 * @param aResult Reopened output archive.
 * @param aRack Physical slot colors indexed from one.
 * @param aCount Expected number of physical and virtual tools.
 * @param aEdits Overrides keyed by one-based XML paint leaf.
 * @param aMap Final source-to-destination assignments.
 * @param aVerification Progress range used for the verification pass.
 * @param aDelta Expected XY translation of converted faces.
 *
 * @return None.
 * @throws std::runtime_error If the saved geometry or assignments disagree with the preview.
 */
//------------------------------------------------------------------------------
static void verifyFaces(const Project &aOriginal, const Project &aResult, const Palette &aRack, int aCount,
                        const PartEdits &aEdits, const Mapping &aMap, ProgressRange &aVerification, const QPointF &aDelta)
{
   require(!aOriginal.mScene.mFaces.isEmpty() && aOriginal.mScene.mFaces.size() == aResult.mScene.mFaces.size(),
           "Saved part geometry could not be verified.");
   if (aOriginal.needsConversion())
   {
      require(aResult.mColors.size() == aCount, "Converted slot count differs from profile.");
      for (int tI : aRack.keys())
      {
         require(aResult.mColors.contains(tI) && aResult.mColors.value(tI).rgb() == aRack.value(tI).rgb(),
                 "Converted filament color verification failed.");
      }
   }
   // Check the transformed geometry and the effective destination of each paint leaf.
   int tEdited = 0;
   for (int tI = 0; tI < aOriginal.mScene.mFaces.size(); ++tI)
   {
      if (tI % 8192 == 0)
      {
         aVerification.report(98);
      }
      const Face &tF = aOriginal.mScene.mFaces.at(tI);
      if (aOriginal.needsConversion())
      {
         const Face &tSaved = aResult.mScene.mFaces.at(tI);
         const QVector3D tOffset(aDelta);
         require((tF.mA + tOffset - tSaved.mA).length() < .001f &&
                     (tF.mB + tOffset - tSaved.mB).length() < .001f &&
                     (tF.mC + tOffset - tSaved.mC).length() < .001f,
                 "Converted geometry differs from the preview.");
      }
      if (aEdits.contains(tF.mLeaf))
      {
         ++tEdited;
      }
      require(aResult.mScene.mFaces.at(tI).mTool == aEdits.value(tF.mLeaf, aMap.value(tF.mTool)),
              "Saved part assignment differs from the preview.");
   }
   require(tEdited == aEdits.size(), "Part is missing or shares a mesh with another instance.");
}

//------------------------------------------------------------------------------
/**
 * @brief Verify a remapped temporary archive before committing the destination.
 *
 * @details The original file must still match the digest recorded at load time. Perform conversion or
 *    in-place archive rewriting on a temporary file. Reopen it independently before publishing.
 *
 * @param aOutput Destination filename, distinct from the input archive.
 * @param aMap Source-to-destination assignments.
 * @param aRack Physical slot colors.
 * @param aEdits One-based XML leaf IDs mapped to physical or virtual destinations.
 * @param aProgress Optional progress receiver.
 * @param aMixes Ordered virtual tool recipes.
 *
 * @return None.
 * @throws std::runtime_error The input changed, a mapping is invalid, verification fails or the output
 *    cannot be committed.
 */
//------------------------------------------------------------------------------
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
   // Resolve every source before allocating a temporary output archive.
   for (int tI : mUsed)
   {
      require(aMap.value(tI) >= 1 && aMap.value(tI) <= tCount, "Select a destination for every tool.");
      tExpected.insert(aMap.value(tI));
   }
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      require(aRack.value(tI).isValid(), "Set each printer color.");
   }
   // Keep temporary files scoped to this operation so failures also clean them up.
   QTemporaryDir tDir;
   // The temporary copy isolates archive mutations from the user's output path.
   QString tCopy = tDir.filePath("copy.3mf");
   copyOriginal(tDir, tCopy, mPath, mDigest, aProgress);
   for (int tTarget : aEdits)
   {
      require(tTarget >= 1 && tTarget <= tCount, "Invalid part assignment.");
   }
   const BedPlacement tBed = BedPlacement::plan(*this);
   ProgressRange tMapping(aProgress, 5, 70);
   if (needsConversion())
   {
      Project tValidation;
      ProgressRange tPaint(&tMapping, 0, 80);
      const QByteArray tModel = model(mConvertedModel, tValidation, &aMap, aEdits, &tPaint, tBed);
      const QByteArray tParts = assignments(mConvertedParts, tValidation, &aMap);
      StudioImport::write(tCopy, tModel, tParts, aRack, &tMapping, aMixes, mOutputTarget, mOutputWeights, tBed);
   }
   else
   {
      process(tCopy, &aMap, &aRack, false, aEdits, aProgress ? &tMapping : nullptr, 0, aMixes, mOutputTarget,
              mOutputWeights, tBed);
   }
   // Reopen the completed member set before allowing the destination to change.
   ProgressRange tVerification(aProgress, 70, 93, QStringLiteral("Verifying mapped tools and parts"));
   tVerification.report(0);
   const QJsonArray tExpectedMixes =
       ColorMix::encode(aRack, aMixes, mOutputWeights).value("virtual_extruders").toArray();
   // A tool set proves that the right IDs exist, but swapping two parts
   // would leave that set unchanged. Local edits and converted geometry
   // therefore require the face-by-face verification path.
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
      verifyFaces(*this, tResult, aRack, tCount, aEdits, aMap, tVerification, tBed.mDelta);
   }
   // Publish only the copy that passed all checks.
   commitCopy(tCopy, aOutput, aProgress);
}

//------------------------------------------------------------------------------
/**
 * @brief Check whether the caller must choose a build plate before proceeding.
 *
 * @details A multi-plate inventory alone has no selected geometry to export.
 *
 * @param None.
 *
 * @return True when an occupied build plate must be selected.
 */
//------------------------------------------------------------------------------
bool Project::needsPlate() const
{
   return !mPlate && mPlates.size() > 1;
}

//------------------------------------------------------------------------------
/**
 * @brief Identify projects using Bambu Studio or OrcaSlicer conventions.
 *
 * @details Format recognition and plate selection are separate decisions.
 *
 * @param None.
 *
 * @return True for a Studio-family project.
 */
//------------------------------------------------------------------------------
bool Project::isStudio() const
{
   return mFormat == Studio;
}

//------------------------------------------------------------------------------
/**
 * @brief Check whether export must build a new Prusa archive from normalized geometry.
 *
 * @details The presence of normalized geometry determines which writer owns the output.
 *
 * @param None.
 *
 * @return True if saving requires PrusaSlicer conversion.
 */
//------------------------------------------------------------------------------
bool Project::needsConversion() const
{
   return !mConvertedModel.isEmpty();
}
} // namespace ColorMapper

// UNCLASSIFIED

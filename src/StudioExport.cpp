// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file StudioExport.cpp
 * @brief Assemble a new Prusa archive from converted geometry.
 * @date 2026-12-25
 *
 * @details Conversion creates a new set of relationships. Copying the original slicer's manifest would
 *    leave references to model members that no longer exist. The native Prusa path in Project.cpp
 *    instead edits the existing archive.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "ColorMix.hpp"
#include "StudioImport.hpp"
#include "PrinterTarget.hpp"
#include "Validation.hpp"
#include <QJsonDocument>
#include <memory>
#include <stdexcept>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Build a fresh package.
 *
 * @details No vendor settings, scripts or obsolete relationships are carried over. Nozzle count is
 *    needed for PrusaSlicer's color slots. The normalized mesh and its volume table must agree before
 *    the new Prusa package is finalized.
 *
 * @param aPath Temporary archive to replace with a normalized Prusa project.
 * @param aModel Model XML data.
 * @param aParts Serialized volume settings.
 * @param aRack Physical slot colors.
 * @param aProgress Optional progress receiver.
 * @param aMixes Ordered virtual tool recipes.
 * @param aTarget Export preset ID.
 * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
 * @param aBed Resolved tower policy and coordinates for this export.
 *
 * @return None.
 * @throws std::runtime_error The converted archive cannot be created or finalized.
 */
//------------------------------------------------------------------------------
void StudioImport::write(const QString &aPath, const QByteArray &aModel, const QByteArray &aParts, const Palette &aRack,
                         LoadProgress *aProgress, const QJsonArray &aMixes, const QString &aTarget,
                         const OpticalWeights &aWeights, const BedPlacement &aBed)
{
   QStringList tColors, tNozzles;
   for (int tI = 1; tI <= aRack.size(); ++tI)
   {
      tColors << aRack.value(tI).name().toUpper();
      tNozzles << "0.4";
   }
   QMap<QString, QByteArray> tFiles;
   tFiles["[Content_Types].xml"] =
       "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
       "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
       "<Default Extension=\"model\" ContentType=\"application/vnd.ms-package.3dmanufacturing-3dmodel+xml\"/>"
       "<Default Extension=\"config\" ContentType=\"text/plain\"/></Types>";
   // Write ColorMix metadata only when the destination has virtual tools.
   if (!aMixes.isEmpty())
   {
      tFiles["Metadata/Prusa_Slicer_full_spectrum.json"] =
          QJsonDocument(ColorMix::encode(aRack, aMixes, aWeights)).toJson(QJsonDocument::Compact);
      tFiles["[Content_Types].xml"].replace("</Types>",
                                            "<Default Extension=\"json\" ContentType=\"application/json\"/></Types>");
   }
   tFiles["_rels/.rels"] = "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                           "<Relationship Id=\"rel0\" Target=\"/3D/3dmodel.model\" "
                           "Type=\"http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel\"/></Relationships>";
   // Install the normalized geometry and matching volume ranges as a pair.
   tFiles["3D/3dmodel.model"] = aModel;
   tFiles["Metadata/Slic3r_PE_model.config"] = aParts;
   tFiles["Metadata/Slic3r_PE.config"] =
       QString("; printer_technology = FFF\n; nozzle_diameter = %1\n; extruder_colour = %2\n"
               "; filament_colour = %2\n")
           .arg(tNozzles.join(','), tColors.join(';'))
           .toUtf8();
   QByteArray &tSettings = tFiles["Metadata/Slic3r_PE.config"];
   tSettings = PrinterTarget::apply(aBed.settings(tSettings), aTarget, aRack);
   std::unique_ptr<zip_t, decltype(&zip_discard)> tZip(
       zip_open(aPath.toUtf8().constData(), ZIP_CREATE | ZIP_TRUNCATE, nullptr), zip_discard);
   Validation::require(bool(tZip), "Cannot create temporary PrusaSlicer project.");
   for (QMap<QString, QByteArray>::const_iterator tI = tFiles.constBegin(); tI != tFiles.constEnd(); ++tI)
   {
      zip_source_t *tSource = zip_source_buffer(tZip.get(), tI.value().constData(), tI.value().size(), 0);
      Validation::require(tSource != nullptr, "Cannot allocate archive buffer.");
      if (zip_file_add(tZip.get(), tI.key().toUtf8().constData(), tSource, ZIP_FL_ENC_UTF_8) < 0)
      {
         zip_source_free(tSource);
         throw std::runtime_error("Cannot write PrusaSlicer project member.");
      }
   }
   // Closing the ZIP compresses the retained member buffers.
   if (aProgress)
   {
      aProgress->report(85, QStringLiteral("Compressing PrusaSlicer project"));
   }
   Validation::require(zip_close(tZip.get()) == 0, "Could not finalize converted project.");
   tZip.release();
}
} // namespace ColorMapper

// UNCLASSIFIED

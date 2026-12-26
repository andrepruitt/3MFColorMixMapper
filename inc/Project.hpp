// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Project.hpp
 * @brief Load, remap and verify printable projects.
 * @date 2026-12-25
 *
 * @details The original archive stays untouched. A temporary copy or converted package must pass
 *    verification before it can replace the destination.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PROJECT_HPP
#define COLORMAPPER_PROJECT_HPP

#include "Scene.hpp"
#include <QColor>
#include <QMap>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>

namespace ColorMapper
{
/** Stable values shared by saved profiles, JSON transfers and the profile selector. */
enum class WipeTowerMode
{
   Automatic = 0,
   Enabled = 1,
   Disabled = 2
};

// Tool IDs cross three different boundaries. Source IDs come from the file
// and can have gaps. Rack IDs run from 1 through the active slot count.
// Virtual destination i follows the rack at rack.size() + i + 1 (zero-based i).
// An invalid QColor represents an unknown swatch. Black is a valid filament.
using Palette = QMap<int, QColor>;
using Mapping = QMap<int, int>; // Source ID to destination ID. Zero leaves a source unassigned.
using OpticalWeights = QMap<int, double>;

//------------------------------------------------------------------------------
/**
 * @brief Nominal project height and optional per-filament optical hints.
 *
 * @details The layer height applies to the project. Each optical property uses the source tool
 *    number as its key so missing values leave the remaining spools aligned.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct FilamentOptics
{
   double mHeight = 0;
   Palette mColors;
   QMap<int, double> mOpacity, mDistance;

   //------------------------------------------------------------------------------
   /**
    * @brief Read a layer height in millimeters or a positional list of optical hints.
    *
    * @details Empty fields retain their slot numbers.
    *
    * @param aKey Slicer setting name.
    * @param aValue Raw setting text, including empty list elements.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void read(const QString &aKey, const QString &aValue);

   //------------------------------------------------------------------------------
   /**
    * @brief Estimate relative color contributions for the loaded spools.
    *
    * @details Profile data takes precedence over matching project slots.
    *
    * @param aRack Colors keyed by one-based physical tool number.
    * @param aDetails Optional filament records keyed by decimal slot number.
    *
    * @return Relative multipliers by physical slot. An absent entry has weight 1.
    */
   //------------------------------------------------------------------------------
   OpticalWeights weights(const Palette &aRack, const QJsonObject &aDetails = QJsonObject()) const;
};

//------------------------------------------------------------------------------
/**
 * @brief One-based PrusaSlicer tool numbers.
 *
 * @details Unknown colors are invalid QColors. Public operations throw std::runtime_error on invalid
 *    input or I/O errors.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
struct Project
{
   enum
   {
      MaxTools = 36,
      MaxDestinations = 255
   };
   enum Format
   {
      Prusa,
      Studio,
      Standard,
      Cura,
      Wavefront
   };
   Format mFormat = Prusa;
   QString mFormatName = "PrusaSlicer";
   QString mImportNote;
   QMap<int, QString> mMaterialNames;
   bool mVertexColors = false;
   QSet<int> mUsed;
   Scene mScene;
   FilamentOptics mOptics;
   OpticalWeights mOutputWeights;
   Palette mColors; // Resolved author colors, including unused entries and virtual tools.
   Palette mExtruderColors, mFilamentColors;
   Palette mSuggestedColors; // Editable starting values, never reported as file colors.

   //------------------------------------------------------------------------------
   /**
    * @brief Assemble display swatches without changing the original file palette.
    *
    * @details Use separate suggestions for missing swatches so the original palette remains
    *    inspectable.
    *
    * @param None.
    *
    * @return Palette used to display the loaded project.
    */
   //------------------------------------------------------------------------------
   Palette previewColors() const;
   QSet<int> mObjectTools, mVolumeTools, mFeatureTools, mPaintTools, mMixInputs;
   QJsonArray mMixes;
   QString mPrinterId, mPrinterModel, mPrinterVariant;
   QMap<QString, QString> mBedSettings; // Placement metadata in millimeters.
   WipeTowerMode mOutputTower = WipeTowerMode::Automatic;
   QString mOutputTarget; // Empty preserves the original printer.
   QString mPath;
   QByteArray mDigest; // Binds the preview and any leaf edits to the exact input bytes.
   QMap<int, QString> mPlates;          // Actual plate IDs, with names and instance counts.
   QMap<int, QStringList> mPlateImages; // Candidate archive members, never filesystem paths.
   QMap<int, int> mPlateCounts;
   QMap<int, QString> mPlateNames;
   int mPlate = 0; // Actual archive ID, never the index of a gallery card.
   bool mMultiplePlates = false;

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
   bool needsPlate() const;
   // Shared by value with the worker. Populated when exporting another format to PrusaSlicer.
   QByteArray mConvertedModel, mConvertedParts;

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
   bool isStudio() const;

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
   bool needsConversion() const;
   // -1 requests a choice before reading meshes, 0 opens the first occupied plate.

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
   static Project load(const QString &aPath, LoadProgress *aProgress = nullptr, int aPlate = 0);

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
   QString suggestedName() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Verify a remapped temporary archive before committing the destination.
    *
    * @details The original file must still match the digest recorded at load time. Perform conversion
    *    or in-place archive rewriting on a temporary file. Reopen it independently before publishing.
    *
    * @param aOutput Destination filename, distinct from the input archive.
    * @param aMap Source-to-destination assignments.
    * @param aRack Physical slot colors.
    * @param aEdits One-based XML leaf IDs mapped to physical or virtual destinations.
    * @param aProgress Optional progress receiver.
    * @param aMixes Ordered virtual tool recipes.
    *
    * @return None.
    * @throws std::runtime_error The input changed, a mapping is invalid, verification fails or the
    *    output cannot be committed.
    */
   //------------------------------------------------------------------------------
   void save(const QString &aOutput, const Mapping &aMap, const Palette &aRack, const PartEdits &aEdits = PartEdits(),
             LoadProgress *aProgress = nullptr, const QJsonArray &aMixes = QJsonArray()) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Find the closest usable slot by perceptual color distance.
    *
    * @details A source number is an identity and does not restrict which physical spool may win.
    *
    * @param aColor Filament RGB value.
    * @param aRack Physical slot colors.
    *
    * @return One-based slot number, or zero if the source or every candidate is invalid.
    */
   //------------------------------------------------------------------------------
   static int nearestTool(const QColor &aColor, const Palette &aRack);

   //------------------------------------------------------------------------------
   /**
    * @brief Minimize total assignment cost when slots suffice.
    *
    * @details More sources than slots allow destination reuse. Each additional assignment can displace
    *    a previous choice. Follow the predecessor chain back to restore a complete matching.
    *
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
    *
    * @return Source-to-slot assignments minimizing color distance.
    * @throws std::runtime_error A required color is missing or the available slots cannot satisfy the
    *    assignment.
    */
   //------------------------------------------------------------------------------
   static Mapping match(const Palette &aSource, const Palette &aRack);
};
} // namespace ColorMapper

#endif // COLORMAPPER_PROJECT_HPP

// UNCLASSIFIED

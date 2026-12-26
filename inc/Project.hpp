// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Project.hpp */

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

/** Nominal project height and optional per-filament optical hints. */
struct FilamentOptics
{
   double mHeight = 0;
   Palette mColors;
   QMap<int, double> mOpacity, mDistance;

   //------------------------------------------------------------------------------
   /**
    * @brief Read a layer height in millimeters or a positional list of optical hints. Empty fields retain
    *    their slot numbers.
    *
    * @param aKey Slicer setting name.
    * @param aValue Raw setting text, including empty list elements.
    */
   //------------------------------------------------------------------------------
   void read(const QString &aKey, const QString &aValue);

   //------------------------------------------------------------------------------
   /**
    * @brief Estimate relative color contributions for the loaded spools. Profile data takes precedence
    *    over matching project slots.
    *
    * @param aRack Colors keyed by one-based physical tool number.
    * @param aDetails Optional filament records keyed by decimal slot number.
    * @return Relative multipliers by physical slot. An absent entry has weight 1.
    */
   //------------------------------------------------------------------------------
   OpticalWeights weights(const Palette &aRack, const QJsonObject &aDetails = QJsonObject()) const;
};

/** One-based PrusaSlicer tool numbers. Unknown colors are invalid QColors.
 * Public operations throw std::runtime_error on invalid input or I/O errors. */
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
    * @return True for a Studio-family project.
    */
   //------------------------------------------------------------------------------
   bool isStudio() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Check whether export must build a new Prusa archive from normalized geometry.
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
    * @param aPath Input 3MF archive to open.
    * @param aProgress Optional progress receiver.
    * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
    * @return Parsed project or plate inventory.
    * @throws std::runtime_error The archive is unreadable, unsupported or fails validation.
    */
   //------------------------------------------------------------------------------
   static Project load(const QString &aPath, LoadProgress *aProgress = nullptr, int aPlate = 0);

   //------------------------------------------------------------------------------
   /**
    * @brief Derive the Save As suggestion without creating a file.
    *
    * @return Output path derived from the source name with a mapped suffix.
    */
   //------------------------------------------------------------------------------
   QString suggestedName() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Verify a remapped temporary archive before committing the destination. The original file must
    *    still match the digest recorded at load time.
    *
    * @param aOutput Destination filename, distinct from the input archive.
    * @param aMap Source-to-destination assignments.
    * @param aRack Physical slot colors.
    * @param aEdits One-based XML leaf IDs mapped to physical or virtual destinations.
    * @param aProgress Optional progress receiver.
    * @param aMixes Ordered virtual tool recipes.
    * @throws std::runtime_error The input changed, a mapping is invalid, verification fails or the output
    *    cannot be committed.
    */
   //------------------------------------------------------------------------------
   void save(const QString &aOutput, const Mapping &aMap, const Palette &aRack, const PartEdits &aEdits = PartEdits(),
             LoadProgress *aProgress = nullptr, const QJsonArray &aMixes = QJsonArray()) const;

   //------------------------------------------------------------------------------
   /**
    * @brief Find the closest usable slot by perceptual color distance.
    *
    * @param aColor Filament RGB value.
    * @param aRack Physical slot colors.
    * @return One-based slot number, or zero if the source or every candidate is invalid.
    */
   //------------------------------------------------------------------------------
   static int nearestTool(const QColor &aColor, const Palette &aRack);

   //------------------------------------------------------------------------------
   /**
    * @brief Minimize total assignment cost when slots suffice. More sources than slots allow destination
    *    reuse.
    *
    * @param aSource Editable source colors.
    * @param aRack Physical slot colors.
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

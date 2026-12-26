// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file StudioImport.hpp
 * @brief Declare the interface to resolve external model references and convert selected plates.
 * @date 2026-12-25
 *
 * @details Identifiers are local to a model member. Follow component relationships before assigning
 *    volume offsets in the output mesh.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_STUDIOIMPORT_HPP
#define COLORMAPPER_STUDIOIMPORT_HPP

#include "BedPlacement.hpp"
#include <zip.h>

namespace ColorMapper
{
/** Read Studio, Orca, Cura and standard material 3MF packages. Normalize their
 * geometry into one Prusa mesh per build item and a volume per mesh part. */
namespace StudioImport
{
//------------------------------------------------------------------------------
/**
 * @brief Normalize a Wavefront file and its local materials into Prusa volumes.
 *
 * @details Build the same intermediate surface used by other conversions after reading the companion
 *    files.
 *
 * @param aPath Path to the OBJ file.
 * @param aProject Receives source colors and normalized geometry.
 * @param aProgress Optional progress receiver.
 *
 * @return None.
 * @throws std::runtime_error If the mesh cannot be converted.
 */
//------------------------------------------------------------------------------
void readObj(const QString &aPath, Project &aProject, LoadProgress *aProgress);

//------------------------------------------------------------------------------
/**
 * @brief Recognize a convertible project or defer native Prusa processing to the caller.
 *
 * @details Return control to the native reader when this archive does not require conversion.
 *
 * @param aZip Open 3MF archive.
 * @param aProject Receives format, plate information and any converted geometry.
 * @param aProgress Optional progress receiver.
 * @param aPlate Negative to request a plate list, zero for the default or a positive plate ID.
 *
 * @return True for an imported model or plate inventory, false to continue native processing.
 * @throws std::runtime_error A recognized package has invalid geometry, metadata or plate references.
 */
//------------------------------------------------------------------------------
bool read(zip_t *aZip, Project &aProject, LoadProgress *aProgress, int aPlate);

//------------------------------------------------------------------------------
/**
 * @brief Write converted objects, part metadata and filament settings.
 *
 * @details The normalized mesh and its volume table must agree before the new Prusa package is
 *    finalized.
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
void write(const QString &aPath, const QByteArray &aModel, const QByteArray &aParts, const Palette &aRack,
           LoadProgress *aProgress, const QJsonArray &aMixes = QJsonArray(), const QString &aTarget = QString(),
           const OpticalWeights &aWeights = OpticalWeights(), const BedPlacement &aBed = BedPlacement());
} // namespace StudioImport
} // namespace ColorMapper

#endif // COLORMAPPER_STUDIOIMPORT_HPP

// UNCLASSIFIED

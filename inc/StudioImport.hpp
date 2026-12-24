// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file StudioImport.hpp */

#ifndef COLORMAPPER_STUDIOIMPORT_HPP
#define COLORMAPPER_STUDIOIMPORT_HPP

#include "Project.hpp"
#include <zip.h>

namespace ColorMapper
{
/** Read Studio, Orca, Cura and standard material 3MF packages. Normalize their
 * geometry into one Prusa mesh per build item and a volume per mesh part. */
namespace StudioImport
{
/**
 * @param aZip Open 3MF archive.
 * @param aProject Project being processed.
 * @param aProgress Optional progress receiver.
 * @param aPlate Build plate ID or selection mode.
 * @return True when the archive was recognized and imported.
 */
bool read(zip_t *aZip, Project &aProject, LoadProgress *aProgress, int aPlate);
/**
 * Write converted objects, part metadata and filament settings.
 * @param aPath File path.
 * @param aModel Model XML data.
 * @param aParts Serialized volume settings.
 * @param aRack Physical slot colors.
 * @param aProgress Optional progress receiver.
 * @param aMixes Ordered virtual tool recipes.
 * @param aTarget Export preset ID.
 */
void write(const QString &aPath, const QByteArray &aModel, const QByteArray &aParts, const Palette &aRack,
           LoadProgress *aProgress, const QJsonArray &aMixes = QJsonArray(), const QString &aTarget = QString(),
           const OpticalWeights &aWeights = OpticalWeights());
} // namespace StudioImport
} // namespace ColorMapper

#endif // COLORMAPPER_STUDIOIMPORT_HPP

// UNCLASSIFIED

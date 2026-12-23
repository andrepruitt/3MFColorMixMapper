#pragma once
#include "Project.h"
#include <zip.h>

/** Read Studio, Orca, Cura and standard material 3MF packages. Normalize their
 * geometry into one Prusa mesh per build item and a volume per mesh part. */
namespace StudioImport
{
bool read(zip_t *aZip, Project &aProject, LoadProgress *aProgress, int aPlate);
void write(const QString &aPath, const QByteArray &aModel, const QByteArray &aParts,
           const Palette &aRack, LoadProgress *aProgress, const QJsonArray &aMixes = QJsonArray(),
           const QString &aTarget = QString());
}

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterTarget.hpp */

#ifndef COLORMAPPER_PRINTERTARGET_HPP
#define COLORMAPPER_PRINTERTARGET_HPP

#include "Project.hpp"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <stdexcept>

namespace ColorMapper
{
/** Only packaged presets supply machine commands. Project strings are labels. */
namespace PrinterTarget
{
/**
 * @return Bundled printer definitions.
 */
QJsonObject catalog();

/**
 * @param aName Printer name or preset ID.
 * @return Machine settings for the named preset.
 */
QJsonObject settings(const QString &aName);

/**
 * @param aName Printer name or preset ID.
 * @return Physical slot count for the selected preset.
 */
int count(const QString &aName);

/**
 * @param aName Printer name or preset ID.
 * @return Resource path of the printer thumbnail.
 */
QString image(const QString &aName);

/**
 * Resolve an imported preset for display only. Never change export settings here.
 * @param aProject Project being processed.
 * @return Matching catalog preset for the source.
 */
QString originalPreset(const Project &aProject);

/**
 * Remove old machine options, including keys absent from the destination.
 * Keep mapped colors, part assignments and unrelated print and material options.
 * @param aData Input data.
 * @param aName Printer name or preset ID.
 * @param aRack Physical slot colors.
 * @return Updated slicer configuration bytes.
 */
QByteArray apply(const QByteArray &aData, const QString &aName, const Palette &aRack);
} // namespace PrinterTarget
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERTARGET_HPP

// UNCLASSIFIED

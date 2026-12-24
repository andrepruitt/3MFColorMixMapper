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
//------------------------------------------------------------------------------
/**
 * @brief Access the bundled target printer definitions.
 *
 * @return Bundled printer definitions.
 */
//------------------------------------------------------------------------------
QJsonObject catalog();

//------------------------------------------------------------------------------
/**
 * @brief Look up the slicer fields associated with a printer and nozzle preset.
 *
 * @param aName Printer name or preset ID.
 * @return Machine settings for the named preset.
 */
//------------------------------------------------------------------------------
QJsonObject settings(const QString &aName);

//------------------------------------------------------------------------------
/**
 * @brief Derive the physical tool count from the preset's nozzle list.
 *
 * @param aName Printer name or preset ID.
 * @return Number of slots, or zero if nozzle information is unavailable.
 */
//------------------------------------------------------------------------------
int count(const QString &aName);

//------------------------------------------------------------------------------
/**
 * @brief Locate the bundled illustration for the selected printer.
 *
 * @param aName Printer name or preset ID.
 * @return Resource path of the printer thumbnail.
 */
//------------------------------------------------------------------------------
QString image(const QString &aName);

//------------------------------------------------------------------------------
/**
 * @brief Resolve an imported preset for display only. Never change export settings here.
 *
 * @param aProject Project being processed.
 * @return Matching catalog preset for the source.
 */
//------------------------------------------------------------------------------
QString originalPreset(const Project &aProject);

//------------------------------------------------------------------------------
/**
 * @brief Remove old machine options, including keys absent from the destination. Keep mapped colors, part
 *    assignments and unrelated print and material options.
 *
 * @param aData Input data.
 * @param aName Printer name or preset ID.
 * @param aRack Physical slot colors.
 * @return Updated slicer configuration bytes.
 * @throws std::runtime_error The selected preset and physical rack are incompatible.
 */
//------------------------------------------------------------------------------
QByteArray apply(const QByteArray &aData, const QString &aName, const Palette &aRack);
} // namespace PrinterTarget
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERTARGET_HPP

// UNCLASSIFIED

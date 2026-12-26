// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterTarget.hpp
 * @brief Declare the interface to apply a selected machine preset to Prusa project settings.
 * @date 2026-12-25
 *
 * @details Machine commands come from the bundled catalog. Purge table dimensions follow the physical
 *    slots even when virtual colors are present.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
 * @details The packaged JSON is loaded once for all printer picker operations.
 *
 * @param None.
 *
 * @return Bundled printer definitions.
 */
//------------------------------------------------------------------------------
QJsonObject catalog();

//------------------------------------------------------------------------------
/**
 * @brief Look up the slicer fields associated with a printer and nozzle preset.
 *
 * @details Each catalog ID includes the nozzle variant, so the exact key matters.
 *
 * @param aName Printer name or preset ID.
 *
 * @return Machine settings for the named preset.
 */
//------------------------------------------------------------------------------
QJsonObject settings(const QString &aName);

//------------------------------------------------------------------------------
/**
 * @brief Derive the physical tool count from the preset's nozzle list.
 *
 * @details A repeated nozzle diameter still denotes a distinct physical slot.
 *
 * @param aName Printer name or preset ID.
 *
 * @return Number of slots, or zero if nozzle information is unavailable.
 */
//------------------------------------------------------------------------------
int count(const QString &aName);

//------------------------------------------------------------------------------
/**
 * @brief Locate the bundled illustration for the selected printer.
 *
 * @details Related nozzle variants may share the same photograph.
 *
 * @param aName Printer name or preset ID.
 *
 * @return Resource path of the printer thumbnail.
 */
//------------------------------------------------------------------------------
QString image(const QString &aName);

//------------------------------------------------------------------------------
/**
 * @brief Resolve an imported preset for display only.
 *
 * @details Never change export settings here. Prefer an exact profile ID before attempting a model and
 *    nozzle match.
 *
 * @param aProject Project being processed.
 *
 * @return Matching catalog preset for the source.
 */
//------------------------------------------------------------------------------
QString originalPreset(const Project &aProject);

//------------------------------------------------------------------------------
/**
 * @brief Remove old machine options, including keys absent from the destination.
 *
 * @details Keep mapped colors, part assignments and unrelated print and material options. Remove
 *    machine-specific fields from the input before installing the trusted target preset.
 *
 * @param aData Input data.
 * @param aName Printer name or preset ID.
 * @param aRack Physical slot colors.
 *
 * @return Updated slicer configuration bytes.
 * @throws std::runtime_error The selected preset and physical rack are incompatible.
 */
//------------------------------------------------------------------------------
QByteArray apply(const QByteArray &aData, const QString &aName, const Palette &aRack);
} // namespace PrinterTarget
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERTARGET_HPP

// UNCLASSIFIED

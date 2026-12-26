// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterIcons.hpp
 * @brief Declare the interface to draw compact illustrations for printer families.
 * @date 2026-12-25
 *
 * @details The same preset can appear at several widget sizes. Keep the illustration independent of
 *    the active spool palette.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PRINTERICONS_HPP
#define COLORMAPPER_PRINTERICONS_HPP

#include "PrinterProfiles.hpp"
#include <QIcon>
#include <QPainter>
#include <QPixmap>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Draw equipment silhouettes and the input count at double resolution.
 *
 * @details Render at a larger working resolution so the edges survive downsampling in the picker.
 *
 * @param aModel Printer model.
 *
 * @return Icon for the specified printer.
 */
//------------------------------------------------------------------------------
QIcon printerIcon(const PrinterPreset &aModel);
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERICONS_HPP

// UNCLASSIFIED

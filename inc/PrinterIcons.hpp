// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterIcons.hpp */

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
 * @param aModel Printer model.
 * @return Icon for the specified printer.
 */
//------------------------------------------------------------------------------
QIcon printerIcon(const PrinterPreset &aModel);
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERICONS_HPP

// UNCLASSIFIED

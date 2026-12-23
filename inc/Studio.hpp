// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Studio.hpp */

#ifndef COLORMAPPER_STUDIO_HPP
#define COLORMAPPER_STUDIO_HPP

#include "Destination.hpp"
#include "SourceButton.hpp"
#include "SpoolButton.hpp"
#include <QLabel>
#include <QHBoxLayout>
#include <QButtonGroup>

#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QComboBox>
#include "ColorMix.hpp"
#include <QHelpEvent>
#include <QToolTip>
#include <QVariant>
#include <QWheelEvent>
#include <QResizeEvent>

namespace ColorMapper
{
namespace Studio
{
enum Glyph
{
   Logo,
   Folder,
   Save,
   Undo,
   Redo,
   Orbit,
   Pan,
   Zoom,
   Expand,
   Reset,
   Match,
   Edit,
   Cube,
   Check
};

/**
 * Draw at double resolution for high-density laptop screens.
 * @param aG Icon glyph.
 * @return Rendered toolbar glyph.
 */
QIcon icon(Glyph aG);

/**
 * Approximate labels only. Matching and export keep the exact RGB values.
 * @param aColor Filament RGB value.
 * @return Human-readable color label.
 */
QString colorName(const QColor &aColor);

/**
 * Show relative recipe weights as shares. Gradient stops describe height instead.
 * @param aMix Blend recipe.
 * @param aColors Palette indexed by tool ID.
 * @param aVirtual Virtual slot number.
 * @param aTool One-based tool ID.
 * @param aColor Filament RGB value.
 * @param aOriginal Original project value.
 * @return Blend components and their proportions.
 */
QString mixTip(const QJsonObject &aMix, const Palette &aColors, int aVirtual, int aTool, const QColor &aColor,
               bool aOriginal = false);

/**
 * Tint only the wound filament. Preserve highlights and the neutral flanges.
 * @param aColor Filament RGB value.
 * @return Filament spool icon.
 */
QIcon spool(const QColor &aColor);

/**
 * @param aColor Filament RGB value.
 * @return Shaded color icon for the destination menu.
 */
QIcon sphere(QColor aColor);

/**
 * @param aLayout Destination toolbar layout.
 * @param aGlyph Icon glyph.
 * @param aTip Hover description.
 * @param aText Text to process.
 * @return Toolbar button added to the supplied layout.
 */
QPushButton *action(QHBoxLayout *aLayout, Glyph aGlyph, const QString &aTip, const QString &aText = QString());

/**
 * Group mutually exclusive tool buttons.
 * @param aParent Owning Qt widget.
 * @param aFirst First button in the group.
 * @param aSecond Second button in the group.
 */
void pairButtons(QWidget *aParent, QPushButton *aFirst, QPushButton *aSecond);

/**
 * @return Application style sheet.
 */
QString theme();
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_STUDIO_HPP

// UNCLASSIFIED

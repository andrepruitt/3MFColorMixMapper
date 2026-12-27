// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Studio.hpp
 * @brief Declare the interface to provide shared artwork, color labels and widget styling.
 * @date 2026-12-25
 *
 * @details The mapping controls and previews share a visual vocabulary so a color or tool is
 *    recognizable across workflow steps.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
//------------------------------------------------------------------------------
/**
 * @brief Install the illustrated preview or Auto-match menu.
 * @details Retain the original item order and user data used by undo and redo.
 * @param aBox Populated mode selector.
 * @param aPreview True for the mapped preview.
 * @return None.
 */
//------------------------------------------------------------------------------
void illustrateChoices(QComboBox *aBox, bool aPreview);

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

//------------------------------------------------------------------------------
/**
 * @brief Draw at double resolution for high-density laptop screens.
 *
 * @details Glyphs share a coordinate frame so they align in the action bar.
 *
 * @param aG Icon glyph.
 *
 * @return Rendered toolbar glyph.
 */
//------------------------------------------------------------------------------
QIcon icon(Glyph aG);

//------------------------------------------------------------------------------
/**
 * @brief Approximate labels only.
 *
 * @details Matching and export keep the exact RGB values. The closest display name is descriptive
 *    only. The stored RGB value remains unchanged.
 *
 * @param aColor Filament RGB value.
 *
 * @return Human-readable color label.
 */
//------------------------------------------------------------------------------
QString colorName(const QColor &aColor);

//------------------------------------------------------------------------------
/**
 * @brief Show relative recipe weights as shares.
 *
 * @details Gradient stops describe height instead. Component percentages refer to the printable recipe
 *    and the tool numbers of the supplied rack.
 *
 * @param aMix Blend recipe.
 * @param aColors Palette indexed by tool ID.
 * @param aVirtual Virtual slot number.
 * @param aTool One-based tool ID.
 * @param aColor Filament RGB value.
 * @param aOriginal Original project value.
 *
 * @return Blend components and their proportions.
 */
//------------------------------------------------------------------------------
QString mixTip(const QJsonObject &aMix, const Palette &aColors, int aVirtual, int aTool, const QColor &aColor,
               bool aOriginal = false);

//------------------------------------------------------------------------------
/**
 * @brief Tint only the wound filament.
 *
 * @details Preserve highlights and the neutral flanges. The spool illustration is keyed by the
 *    selected physical swatch.
 *
 * @param aColor Filament RGB value.
 *
 * @return Filament spool icon.
 */
//------------------------------------------------------------------------------
QIcon spool(const QColor &aColor);

//------------------------------------------------------------------------------
/**
 * @brief Draw a shaded swatch for a destination menu entry.
 *
 * @details Highlights give the sample depth while the underlying RGB value remains available to the
 *    editor.
 *
 * @param aColor Filament RGB value.
 *
 * @return Shaded color icon for the destination menu.
 */
//------------------------------------------------------------------------------
QIcon sphere(QColor aColor);

//------------------------------------------------------------------------------
/**
 * @brief Add a button with the requested glyph and help text to a toolbar.
 *
 * @details Use a shared button treatment for actions that appear in different panels.
 *
 * @param aLayout Destination toolbar layout.
 * @param aGlyph Icon glyph.
 * @param aTip Hover description.
 * @param aText Button caption.
 *
 * @return Toolbar button added to the supplied layout.
 */
//------------------------------------------------------------------------------
QPushButton *action(QHBoxLayout *aLayout, Glyph aGlyph, const QString &aTip, const QString &aText = QString());

//------------------------------------------------------------------------------
/**
 * @brief Group mutually exclusive tool buttons.
 *
 * @details The pair behaves as one visual group while retaining two distinct actions.
 *
 * @param aParent Owning Qt widget.
 * @param aFirst First button in the group.
 * @param aSecond Second button in the group.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void pairButtons(QWidget *aParent, QPushButton *aFirst, QPushButton *aSecond);

//------------------------------------------------------------------------------
/**
 * @brief Supply the shared Qt style sheet for the application.
 *
 * @details Keep the application palette and state-specific selectors in one stylesheet.
 *
 * @param None.
 *
 * @return Application style sheet.
 */
//------------------------------------------------------------------------------
QString theme();
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_STUDIO_HPP

// UNCLASSIFIED

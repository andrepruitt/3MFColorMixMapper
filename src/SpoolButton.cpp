// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file SpoolButton.cpp
 * @brief Draw a selectable physical filament spool.
 * @date 2026-12-25
 *
 * @details The painter represents the loaded color and the selection state in the limited space of a
 *    rack cell.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "Studio.hpp"

namespace ColorMapper
{
namespace Studio
{
//------------------------------------------------------------------------------
/**
 * @brief Initialize SpoolButton for selecting a filament slot.
 *
 * @details The rack owns the button and routes clicks according to the selected workflow step.
 *
 * @param aParent Owning Qt widget.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
SpoolButton::SpoolButton(QWidget *aParent) : QPushButton(aParent)
{
}

//------------------------------------------------------------------------------
/**
 * @brief Draw the visible area requested by Qt.
 *
 * @details Use the physical filament color as the primary cue and indicate selection separately.
 *
 * @param 1 Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void SpoolButton::paintEvent(QPaintEvent *)
{
   // Use widget coordinates for this paint pass.
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   const bool tActive = isChecked() || property("linked").toBool();
   const bool tHover = underMouse() || hasFocus();
   tPainter.setPen(QPen(QColor(tActive ? "#ff7613" : tHover ? "#ffc38c" : "#606165"), tActive ? 3 : 1));
   tPainter.setBrush(QColor(isDown() ? "#52301a" : tHover ? "#292a2e" : "#1a1b1e"));
   tPainter.drawRoundedRect(rect().adjusted(2, 2, -2, -2), 10, 10);
   const QRect tArt = rect().adjusted(7, 5, -7, -27);
   icon().paint(&tPainter, tArt, Qt::AlignCenter);
   QFont tFont = font();
   tFont.setPixelSize(15);
   tFont.setBold(true);
   tPainter.setFont(tFont);
   tPainter.setPen(Qt::white);
   tPainter.drawText(QRect(4, height() - 27, width() - 8, 25), Qt::AlignCenter, text().section(' ', 0, 0));
   if (tActive)
   {
      static const QIcon tCheck = Studio::icon(Check);
      tCheck.paint(&tPainter, width() - 30, 5, 25, 25);
   }
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED

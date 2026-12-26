// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Destination.cpp
 * @brief Present a destination choice in a mapping row.
 * @date 2026-12-25
 *
 * @details Scrolling the list should not change a mapping. Focus and deliberate activation distinguish
 *    browsing from editing.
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
 * @brief Handle destination control events and delegate unhandled events to Qt.
 *
 * @details Handle interaction at the combo box boundary so the containing row remains selectable.
 *
 * @param aEvent Qt event being processed.
 *
 * @return True when the control handles the event.
 */
//------------------------------------------------------------------------------
bool Destination::event(QEvent *aEvent)
{
   if (aEvent->type() == QEvent::ToolTip && currentData(Qt::ToolTipRole).isValid())
   {
      QHelpEvent *tHelp = static_cast<QHelpEvent *>(aEvent);
      QToolTip::showText(tHelp->globalPos(), currentData(Qt::ToolTipRole).toString(), this);
      return true;
   }
   return QComboBox::event(aEvent);
}

//------------------------------------------------------------------------------
/**
 * @brief Handle wheel input without changing tool assignments.
 *
 * @details The tool list can scroll without accidentally choosing a neighboring destination.
 *
 * @param aEvent Qt event being processed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Destination::wheelEvent(QWheelEvent *aEvent)
{
   aEvent->ignore();
}

//------------------------------------------------------------------------------
/**
 * @brief Keep a visible affordance even with platform styles that omit the arrow.
 *
 * @details The collapsed control must show the current swatch even when the popup is closed.
 *
 * @param aEvent Qt event being processed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void Destination::paintEvent(QPaintEvent *aEvent)
{
   QComboBox::paintEvent(aEvent);
   // Use widget coordinates for this paint pass.
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setPen(QPen(QColor("#eeeeee"), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
   tPainter.translate(width() - 17, height() / 2);
   tPainter.drawPolyline(QPolygon() << QPoint(-6, -3) << QPoint(0, 3) << QPoint(6, -3));
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED

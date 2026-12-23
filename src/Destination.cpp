// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Destination.cpp */

#include "Studio.hpp"

namespace ColorMapper
{
namespace Studio
{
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

void Destination::wheelEvent(QWheelEvent *aEvent)
{
   aEvent->ignore();
}

void Destination::paintEvent(QPaintEvent *aEvent)
{
   QComboBox::paintEvent(aEvent);
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setPen(QPen(QColor("#eeeeee"), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
   tPainter.translate(width() - 17, height() / 2);
   tPainter.drawPolyline(QPolygon() << QPoint(-6, -3) << QPoint(0, 3) << QPoint(6, -3));
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED

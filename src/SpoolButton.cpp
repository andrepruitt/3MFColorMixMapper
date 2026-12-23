// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file SpoolButton.cpp */

#include "Studio.hpp"

namespace ColorMapper
{
namespace Studio
{
SpoolButton::SpoolButton(QWidget *aParent) : QPushButton(aParent)
{
}

void SpoolButton::paintEvent(QPaintEvent *)
{
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   const bool tActive = isChecked() || property("linked").toBool();
   const bool tHover = underMouse() || hasFocus();
   tPainter.setPen(QPen(QColor(tActive ? "#ff7613" : tHover ? "#ffc38c" : "#606165"), tActive ? 3 : 1));
   tPainter.setBrush(QColor(isDown() ? "#52301a" : tHover ? "#292a2e" : "#1a1b1e"));
   tPainter.drawRoundedRect(rect().adjusted(2, 2, -2, -2), 10, 10);
   const QRect tArt = rect().adjusted(10, 12, -10, -33);
   icon().paint(&tPainter, tArt, Qt::AlignCenter);
   QFont tFont = font();
   tFont.setPixelSize(width() < 138 ? 13 : 17);
   tPainter.setFont(tFont);
   tPainter.setPen(Qt::white);
   tPainter.drawText(QRect(4, height() - 32, width() - 8, 25), Qt::AlignCenter,
                     tPainter.fontMetrics().elidedText(text(), Qt::ElideRight, width() - 8));
   if (tActive)
   {
      static const QIcon tCheck = Studio::icon(Check);
      tCheck.paint(&tPainter, width() - 30, 5, 25, 25);
   }
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED

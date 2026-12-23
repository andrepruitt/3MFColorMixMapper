// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file SourceButton.cpp */

#include "Studio.hpp"

namespace ColorMapper
{
namespace Studio
{
QString SourceButton::sourceLabel() const
{
   return property("virtualName").isValid() ? property("virtualName").toString() : property("number").toString();
}

int SourceButton::numberWidth() const
{
   return qMax(28, fontMetrics().horizontalAdvance(sourceLabel()) + 8);
}

SourceButton::SourceButton(QWidget *aParent) : QPushButton(aParent), mSwatch(new QPushButton(this))
{
   mSwatch->setObjectName("sourceSwatch");
   mSwatch->setCursor(Qt::PointingHandCursor);
   mSwatch->setStyleSheet("QPushButton {padding:0; border:none; background:transparent;}"
                          "QPushButton:hover, QPushButton:focus {background:#56585b; border-radius:20px;}");
}

QPushButton *SourceButton::swatch() const
{
   return mSwatch;
}

void SourceButton::resizeEvent(QResizeEvent *aEvent)
{
   QPushButton::resizeEvent(aEvent);
   const int tSize = qMin(44, height() - 4);
   mSwatch->setGeometry(numberWidth() + 5, (height() - tSize) / 2, tSize, tSize);
   mSwatch->setIconSize(QSize(tSize, tSize));
}

void SourceButton::paintEvent(QPaintEvent *)
{
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setPen(underMouse() || hasFocus() ? QColor("#ffab67") : QColor(Qt::white));
   tPainter.drawText(QRect(0, 0, numberWidth(), height()), Qt::AlignCenter, sourceLabel());
   const QRect tLabel = rect().adjusted(mSwatch->geometry().right() + 12, 0, 0, 0);
   tPainter.drawText(tLabel, Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(text(), Qt::ElideRight, tLabel.width()));
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED

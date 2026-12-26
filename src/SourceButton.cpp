// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file SourceButton.cpp
 * @brief Show an editable source swatch and tool label.
 * @date 2026-12-25
 *
 * @details The swatch and the rest of the button have different actions. Hit testing must follow the
 *    same geometry used for painting.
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
 * @brief Format the source identity shown alongside the color swatch.
 *
 * @details Separate the display label from the numeric identity used for mappings.
 *
 * @param None.
 *
 * @return Display label for the specified source tool.
 */
//------------------------------------------------------------------------------
QString SourceButton::sourceLabel() const
{
   return property("virtualName").isValid() ? property("virtualName").toString() : property("number").toString();
}

//------------------------------------------------------------------------------
/**
 * @brief Reserve horizontal space for the source tool label.
 *
 * @details Reserve space for all digits when the imported model has many sources.
 *
 * @param None.
 *
 * @return Width in pixels reserved for the tool number.
 */
//------------------------------------------------------------------------------
int SourceButton::numberWidth() const
{
   return qMax(28, fontMetrics().horizontalAdvance(sourceLabel()) + 8);
}

//------------------------------------------------------------------------------
/**
 * @brief Initialize SourceButton for selecting or editing a source tool.
 *
 * @details The selection target and the editable swatch occupy separate regions of one row.
 *
 * @param aParent Owning Qt widget.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
SourceButton::SourceButton(QWidget *aParent) : QPushButton(aParent), mSwatch(new QPushButton(this))
{
   mSwatch->setObjectName("sourceSwatch");
   mSwatch->setCursor(Qt::PointingHandCursor);
   mSwatch->setStyleSheet("QPushButton {padding:0; border:none; background:transparent;}"
                          "QPushButton:hover, QPushButton:focus {background:#56585b; border-radius:20px;}");
}

//------------------------------------------------------------------------------
/**
 * @brief Access the color editor button independently of the tool selection.
 *
 * @details Use the current widget geometry so a resized swatch remains clickable.
 *
 * @param None.
 *
 * @return Independently clickable source color button.
 */
//------------------------------------------------------------------------------
QPushButton *SourceButton::swatch() const
{
   return mSwatch;
}

//------------------------------------------------------------------------------
/**
 * @brief Reposition the swatch after a row size change.
 *
 * @details Update the interactive region when the row width changes.
 *
 * @param aEvent Qt event being processed.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void SourceButton::resizeEvent(QResizeEvent *aEvent)
{
   QPushButton::resizeEvent(aEvent);
   const int tSize = qMin(32, height() - 4);
   mSwatch->setGeometry(numberWidth() + 5, (height() - tSize) / 2, tSize, tSize);
   mSwatch->setIconSize(QSize(tSize, tSize));
}

//------------------------------------------------------------------------------
/**
 * @brief Draw the visible area requested by Qt.
 *
 * @details Draw the selection and tool label without obscuring the color picker target.
 *
 * @param 1 Qt event supplied by the widget framework.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void SourceButton::paintEvent(QPaintEvent *)
{
   // Use widget coordinates for this paint pass.
   QPainter tPainter(this);
   tPainter.setRenderHint(QPainter::Antialiasing);
   tPainter.setPen(underMouse() || hasFocus() ? QColor("#ffab67") : QColor(Qt::white));
   tPainter.drawText(QRect(0, 0, numberWidth(), height()), Qt::AlignCenter, sourceLabel());
   const QRect tLabel = rect().adjusted(mSwatch->geometry().right() + 7, 0, 0, 0);
   tPainter.drawText(tLabel, Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(text(), Qt::ElideRight, tLabel.width()));
}
} // namespace Studio
} // namespace ColorMapper

// UNCLASSIFIED

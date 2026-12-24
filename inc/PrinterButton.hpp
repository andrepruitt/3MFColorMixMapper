// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file PrinterButton.hpp */

#ifndef COLORMAPPER_PRINTERBUTTON_HPP
#define COLORMAPPER_PRINTERBUTTON_HPP

#include "PrinterTarget.hpp"
#include <QPainter>
#include <QPushButton>

namespace ColorMapper
{
/** The entire printer card is a single keyboard-accessible action. */
class PrinterButton : public QPushButton
{
   QPixmap mPhoto;
   QString mName, mCaption;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize PrinterButton for displaying the printer target.
    *
    * @param aParent Owning Qt widget.
    */
   //------------------------------------------------------------------------------
   explicit PrinterButton(QWidget *aParent);

   //------------------------------------------------------------------------------
   /**
    * @brief Update the visible printer image and description.
    *
    * @param aReady Whether a preset is available.
    * @param aName Printer name or preset ID.
    * @param aPreset Printer preset identifier.
    * @param aOriginal Original project value.
    */
   //------------------------------------------------------------------------------
   void setPrinter(bool aReady, const QString &aName, const QString &aPreset, bool aOriginal);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visible area requested by Qt.
    *
    * @param 1 Qt event supplied by the widget framework.
    */
   //------------------------------------------------------------------------------
   void paintEvent(QPaintEvent *) override;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERBUTTON_HPP

// UNCLASSIFIED

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PrinterButton.hpp
 * @brief Declare the interface to show the current target and provide a printer picker shortcut.
 * @date 2026-12-25
 *
 * @details The visible identity may come from the input project or from an explicit profile choice.
 *    The button distinguishes these cases.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_PRINTERBUTTON_HPP
#define COLORMAPPER_PRINTERBUTTON_HPP

#include "PrinterTarget.hpp"
#include <QPainter>
#include <QPushButton>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief The entire printer card is a single keyboard-accessible action.
 *
 * @details The visible identity may come from the input project or from an explicit profile choice.
 *    The button distinguishes these cases.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class PrinterButton : public QPushButton
{
   QPixmap mPhoto;
   QString mName, mCaption;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize PrinterButton for displaying the printer target.
    *
    * @details The parent supplies the active profile and handles the click that opens the target
    *    picker.
    *
    * @param aParent Owning Qt widget.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   explicit PrinterButton(QWidget *aParent);

   //------------------------------------------------------------------------------
   /**
    * @brief Update the visible printer image and description.
    *
    * @details Inherited and explicitly selected presets have different labels even if they share a
    *    photograph.
    *
    * @param aReady Whether a preset is available.
    * @param aName Printer name or preset ID.
    * @param aPreset Printer preset identifier.
    * @param aOriginal Original project value.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void setPrinter(bool aReady, const QString &aName, const QString &aPreset, bool aOriginal);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visible area requested by Qt.
    *
    * @details Leave room for the selection indicator when fitting the printer image and text.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void paintEvent(QPaintEvent *) override;
};
} // namespace ColorMapper

#endif // COLORMAPPER_PRINTERBUTTON_HPP

// UNCLASSIFIED

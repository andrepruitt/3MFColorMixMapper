// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file Destination.hpp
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

#ifndef COLORMAPPER_DESTINATION_HPP
#define COLORMAPPER_DESTINATION_HPP

#include <QComboBox>

namespace ColorMapper
{
namespace Studio
{
//------------------------------------------------------------------------------
/**
 * @brief Scrolling the strip must never silently reassign a source.
 *
 * @details Scrolling the list should not change a mapping. Focus and deliberate activation distinguish
 *    browsing from editing.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class Destination : public QComboBox
{
public:
   using QComboBox::QComboBox;

protected:
   // A blocked index change on undo must still show the current item's recipe.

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
   bool event(QEvent *aEvent) override;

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
   void wheelEvent(QWheelEvent *aEvent) override;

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
   void paintEvent(QPaintEvent *aEvent) override;
};
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_DESTINATION_HPP

// UNCLASSIFIED

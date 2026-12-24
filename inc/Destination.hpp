// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file Destination.hpp */

#ifndef COLORMAPPER_DESTINATION_HPP
#define COLORMAPPER_DESTINATION_HPP

#include <QComboBox>

namespace ColorMapper
{
namespace Studio
{
/** Scrolling the strip must never silently reassign a source. */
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
    * @param aEvent Qt event being processed.
    * @return True when the control handles the event.
    */
   //------------------------------------------------------------------------------
   bool event(QEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Handle wheel input without changing tool assignments.
    *
    * @param aEvent Qt event being processed.
    */
   //------------------------------------------------------------------------------
   void wheelEvent(QWheelEvent *aEvent) override;

   //------------------------------------------------------------------------------
   /**
    * @brief Keep a visible affordance even with platform styles that omit the arrow.
    *
    * @param aEvent Qt event being processed.
    */
   //------------------------------------------------------------------------------
   void paintEvent(QPaintEvent *aEvent) override;
};
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_DESTINATION_HPP

// UNCLASSIFIED

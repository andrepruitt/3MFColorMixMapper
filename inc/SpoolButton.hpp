// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file SpoolButton.hpp */

#ifndef COLORMAPPER_SPOOLBUTTON_HPP
#define COLORMAPPER_SPOOLBUTTON_HPP

#include <QPushButton>

namespace ColorMapper
{
namespace Studio
{
/** Paint the whole tile as one keyboard-accessible button. The pencil is
 * a separate control so editing a color never triggers an assignment. */
class SpoolButton : public QPushButton
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize SpoolButton for selecting a filament slot.
    *
    * @param aParent Owning Qt widget.
    */
   //------------------------------------------------------------------------------
   explicit SpoolButton(QWidget *aParent);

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
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_SPOOLBUTTON_HPP

// UNCLASSIFIED

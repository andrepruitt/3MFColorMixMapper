// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file SpoolButton.hpp
 * @brief Declare the interface to draw a selectable physical filament spool.
 * @date 2026-12-25
 *
 * @details The painter represents the loaded color and the selection state in the limited space of a
 *    rack cell.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_SPOOLBUTTON_HPP
#define COLORMAPPER_SPOOLBUTTON_HPP

#include <QPushButton>

namespace ColorMapper
{
namespace Studio
{
//------------------------------------------------------------------------------
/**
 * @brief Paint the whole tile as one keyboard-accessible button.
 *
 * @details The pencil is a separate control so editing a color never triggers an assignment.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class SpoolButton : public QPushButton
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize SpoolButton for selecting a filament slot.
    *
    * @details The rack owns the button and routes clicks according to the selected workflow step.
    *
    * @param aParent Owning Qt widget.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   explicit SpoolButton(QWidget *aParent);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Draw the visible area requested by Qt.
    *
    * @details Use the physical filament color as the primary cue and indicate selection separately.
    *
    * @param 1 Qt event supplied by the widget framework.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void paintEvent(QPaintEvent *) override;
};
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_SPOOLBUTTON_HPP

// UNCLASSIFIED

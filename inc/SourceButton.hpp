// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file SourceButton.hpp
 * @brief Declare the interface to show an editable source swatch and tool label.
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

#ifndef COLORMAPPER_SOURCEBUTTON_HPP
#define COLORMAPPER_SOURCEBUTTON_HPP

#include <QPushButton>

namespace ColorMapper
{
namespace Studio
{
//------------------------------------------------------------------------------
/**
 * @brief The number and name select a source.
 *
 * @details The swatch owns its mouse events so a color edit cannot also toggle the source or arm a
 *    spool assignment.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class SourceButton : public QPushButton
{
   QPushButton *mSwatch;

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
   QString sourceLabel() const;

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
   int numberWidth() const;

public:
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
   explicit SourceButton(QWidget *aParent);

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
   QPushButton *swatch() const;

protected:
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
   void resizeEvent(QResizeEvent *aEvent) override;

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
   void paintEvent(QPaintEvent *) override;
};
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_SOURCEBUTTON_HPP

// UNCLASSIFIED

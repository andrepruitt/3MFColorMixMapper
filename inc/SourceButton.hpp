// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file SourceButton.hpp */

#ifndef COLORMAPPER_SOURCEBUTTON_HPP
#define COLORMAPPER_SOURCEBUTTON_HPP

#include <QPushButton>

namespace ColorMapper
{
namespace Studio
{
/** The number and name select a source. The swatch owns its mouse events
 * so a color edit cannot also toggle the source or arm a spool assignment. */
class SourceButton : public QPushButton
{
   QPushButton *mSwatch;

   /**
    * @return Display label for the specified source tool.
    */
   QString sourceLabel() const;

   /**
    * @return Width in pixels reserved for the tool number.
    */
   int numberWidth() const;

public:
   /**
    * Initialize SourceButton for selecting or editing a source tool.
    * @param aParent Owning Qt widget.
    */
   explicit SourceButton(QWidget *aParent);

   /**
    * @return Independently clickable source color button.
    */
   QPushButton *swatch() const;

protected:
   /**
    * Reposition the swatch after a row size change.
    * @param aEvent Qt event being processed.
    */
   void resizeEvent(QResizeEvent *aEvent) override;

   /**
    * Draw the visible area requested by Qt.
    */
   void paintEvent(QPaintEvent *) override;
};
} // namespace Studio
} // namespace ColorMapper

#endif // COLORMAPPER_SOURCEBUTTON_HPP

// UNCLASSIFIED

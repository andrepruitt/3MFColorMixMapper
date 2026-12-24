// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ColorRow.hpp */

#ifndef COLORMAPPER_COLORROW_HPP
#define COLORMAPPER_COLORROW_HPP

#include <QLineEdit>
#include <QPushButton>

namespace ColorMapper
{
/** A staged RGB edit. An absent source color can stay unknown. */
class ColorRow : public QWidget
{
   QColor mInitial;
   QPushButton *mSwatch;
   QLineEdit *mHex;
   QString mLabel;
   QPushButton *mRevert;

   //------------------------------------------------------------------------------
   /**
    * @brief Open the color chooser and stage an accepted RGB value.
    */
   //------------------------------------------------------------------------------
   void pick();

   //------------------------------------------------------------------------------
   /**
    * @brief Update the displayed swatch and validation feedback.
    */
   //------------------------------------------------------------------------------
   void refresh();

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the last loaded color, including an unknown value.
    */
   //------------------------------------------------------------------------------
   void restore();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize ColorRow for one editable RGB value.
    *
    * @param aLabel Tool label.
    * @param aColor Filament RGB value.
    * @param aInitial Reset color.
    * @param aSource Source color flag.
    */
   //------------------------------------------------------------------------------
   ColorRow(const QString &aLabel, const QColor &aColor, const QColor &aInitial, bool aSource = false);

   //------------------------------------------------------------------------------
   /**
    * @brief Set the value and reset point for this row.
    *
    * @param aColor Filament RGB value.
    */
   //------------------------------------------------------------------------------
   void load(const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the current editor text without accepting the dialog.
    *
    * @return Parsed RGB value, or an invalid color for unrecognized text.
    */
   //------------------------------------------------------------------------------
   QColor color() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Check the edited color before copying it to the palette.
    *
    * @return True when the supplied color data meets the editor constraints.
    */
   //------------------------------------------------------------------------------
   bool valid() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Validate the row and give the user a chance to correct invalid input.
    *
    * @return True if the value can be applied without a correction prompt.
    */
   //------------------------------------------------------------------------------
   bool check();
};
} // namespace ColorMapper

#endif // COLORMAPPER_COLORROW_HPP

// UNCLASSIFIED

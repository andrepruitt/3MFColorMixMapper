// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ColorRow.hpp
 * @brief Declare the interface to edit one filament color as text or a swatch.
 * @date 2026-12-25
 *
 * @details The dialog stages typed and picked colors together. Restoring a row must also handle files
 *    that supplied no color.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_COLORROW_HPP
#define COLORMAPPER_COLORROW_HPP

#include <QLineEdit>
#include <QPushButton>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief A staged RGB edit.
 *
 * @details An absent source color can stay unknown.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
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
    *
    * @details Canceling the chooser leaves the typed value available for correction.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void pick();

   //------------------------------------------------------------------------------
   /**
    * @brief Update the displayed swatch and validation feedback.
    *
    * @details Derive the swatch from the editor contents rather than a previous accepted color.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void refresh();

   //------------------------------------------------------------------------------
   /**
    * @brief Restore the last loaded color, including an unknown value.
    *
    * @details A source without an author color can return to an unresolved state.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void restore();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize ColorRow for one editable RGB value.
    *
    * @details Keep the name, color field and preview together as one editable row.
    *
    * @param aLabel Tool label.
    * @param aColor Filament RGB value.
    * @param aInitial Reset color.
    * @param aSource Source color flag.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   ColorRow(const QString &aLabel, const QColor &aColor, const QColor &aInitial, bool aSource = false);

   //------------------------------------------------------------------------------
   /**
    * @brief Set the value and reset point for this row.
    *
    * @details Update the reference used by Restore as well as the displayed value.
    *
    * @param aColor Filament RGB value.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void load(const QColor &aColor);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the current editor text without accepting the dialog.
    *
    * @details Parsing the current field does not commit the dialog.
    *
    * @param None.
    *
    * @return Parsed RGB value, or an invalid color for unrecognized text.
    */
   //------------------------------------------------------------------------------
   QColor color() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Check the edited color before copying it to the palette.
    *
    * @details Callers can inspect the value without displaying a validation prompt.
    *
    * @param None.
    *
    * @return True when the supplied color data meets the editor constraints.
    */
   //------------------------------------------------------------------------------
   bool valid() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Validate the row and give the user a chance to correct invalid input.
    *
    * @details Focus the field requiring correction before attempting to leave the row.
    *
    * @param None.
    *
    * @return True if the value can be applied without a correction prompt.
    */
   //------------------------------------------------------------------------------
   bool check();
};
} // namespace ColorMapper

#endif // COLORMAPPER_COLORROW_HPP

// UNCLASSIFIED

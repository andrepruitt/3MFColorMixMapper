// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ColorRow.cpp
 * @brief Edit one filament color as text or a swatch.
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

#include "ColorRow.hpp"
#include <QColorDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QRegularExpression>

namespace ColorMapper
{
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
void ColorRow::pick()
{
   QColor tNew = QColorDialog::getColor(color().isValid() ? color() : QColor(Qt::white), window(), mLabel,
                                        QColorDialog::DontUseNativeDialog);
   if (tNew.isValid())
   {
      mHex->setText(tNew.name().toUpper());
   }
}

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
void ColorRow::refresh()
{
   QColor tColor = color();
   mSwatch->setText(tColor.isValid() ? "" : "?");
   mSwatch->setStyleSheet(QString("background:%1;border:1px solid #777;border-radius:7px;")
                              .arg(tColor.isValid() ? tColor.name() : "#27292c"));
   mHex->setStyleSheet(valid() ? "" : "border:1px solid #ff684b;");
}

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
void ColorRow::restore()
{
   mHex->setText(mInitial.isValid() ? mInitial.name().toUpper() : QString());
}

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
ColorRow::ColorRow(const QString &aLabel, const QColor &aColor, const QColor &aInitial, bool aSource)
    : mInitial(aInitial), mLabel(aLabel)
{
   QHBoxLayout *tRow = new QHBoxLayout(this);
   tRow->setContentsMargins(6, 4, 6, 4);
   tRow->setSpacing(10);
   QLabel *tName = new QLabel(aLabel);
   tName->setMinimumWidth(82);
   tRow->addWidget(tName);
   mSwatch = new QPushButton;
   mSwatch->setFixedSize(55, 34);
   mSwatch->setToolTip("Pick a color for " + aLabel);
   mSwatch->setAccessibleName(mSwatch->toolTip());
   mSwatch->setCursor(Qt::PointingHandCursor);
   tRow->addWidget(mSwatch);
   mHex = new QLineEdit;
   mHex->setAccessibleName(aLabel + " RGB hex");
   mHex->setObjectName(aLabel);
   mHex->setPlaceholderText("Unknown");
   mHex->setText(aColor.isValid() ? aColor.name().toUpper() : QString());
   mHex->setMinimumWidth(100);
   tRow->addWidget(mHex, 1);
   mRevert = new QPushButton("Reset");
   mRevert->setToolTip(mInitial.isValid() ? "Restore " + mInitial.name().toUpper() : "Restore unknown color");
   if (aSource && mInitial.isValid())
   {
      mRevert->setText("Use original");
      QPixmap tSample(16, 16);
      tSample.fill(mInitial);
      mRevert->setIcon(QIcon(tSample));
      mRevert->setToolTip("Use the author's color " + mInitial.name().toUpper());
   }
   tRow->addWidget(mRevert);
   connect(mSwatch, &QPushButton::clicked, this, &ColorRow::pick);
   connect(mHex, &QLineEdit::textChanged, this, &ColorRow::refresh);
   connect(mRevert, &QPushButton::clicked, this, &ColorRow::restore);
   refresh();
}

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
void ColorRow::load(const QColor &aColor)
{
   mInitial = aColor;
   mRevert->setToolTip("Restore " + aColor.name().toUpper());
   restore();
}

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
QColor ColorRow::color() const
{
   static const QRegularExpression tPattern("^#?([0-9a-fA-F]{6})$");
   QRegularExpressionMatch tMatch = tPattern.match(mHex->text().trimmed());
   return tMatch.hasMatch() ? QColor("#" + tMatch.captured(1)) : QColor();
}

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
bool ColorRow::valid() const
{
   return color().isValid() || (!mInitial.isValid() && mHex->text().trimmed().isEmpty());
}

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
bool ColorRow::check()
{
   if (!valid())
   {
      mHex->setFocus();
      mHex->selectAll();
      QMessageBox::warning(this, "Check color", mLabel + " needs six hexadecimal digits, for example #FA6831.");
      return false;
   }
   return true;
}
} // namespace ColorMapper

// UNCLASSIFIED

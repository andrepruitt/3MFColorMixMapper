// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ColorRow.cpp */

#include "ColorRow.hpp"
#include <QColorDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QRegularExpression>

namespace ColorMapper
{
void ColorRow::pick()
{
   QColor tNew = QColorDialog::getColor(color().isValid() ? color() : QColor(Qt::white), window(), mLabel,
                                        QColorDialog::DontUseNativeDialog);
   if (tNew.isValid())
   {
      mHex->setText(tNew.name().toUpper());
   }
}

void ColorRow::refresh()
{
   QColor tColor = color();
   mSwatch->setText(tColor.isValid() ? "" : "?");
   mSwatch->setStyleSheet(QString("background:%1;border:1px solid #777;border-radius:7px;")
                              .arg(tColor.isValid() ? tColor.name() : "#27292c"));
   mHex->setStyleSheet(valid() ? "" : "border:1px solid #ff684b;");
}

void ColorRow::restore()
{
   mHex->setText(mInitial.isValid() ? mInitial.name().toUpper() : QString());
}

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

void ColorRow::load(const QColor &aColor)
{
   mInitial = aColor;
   mRevert->setToolTip("Restore " + aColor.name().toUpper());
   restore();
}

QColor ColorRow::color() const
{
   static const QRegularExpression tPattern("^#?([0-9a-fA-F]{6})$");
   QRegularExpressionMatch tMatch = tPattern.match(mHex->text().trimmed());
   return tMatch.hasMatch() ? QColor("#" + tMatch.captured(1)) : QColor();
}

bool ColorRow::valid() const
{
   return color().isValid() || (!mInitial.isValid() && mHex->text().trimmed().isEmpty());
}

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

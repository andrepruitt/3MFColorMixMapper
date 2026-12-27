// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ObjSizeDialog.cpp
 * @brief Choose physical dimensions for an imported mesh.
 * @date 2026-12-25
 *
 * @details All three dimensions share a scale factor. Updating one dimension must not recursively
 *    trigger changes in the others.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "ObjSizeDialog.hpp"
#include <QComboBox>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <cmath>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Present source units and linked physical dimensions.
 *
 * @details Display the original extents and let one scale drive all dimension controls.
 *
 * @param aSize Raw bounds and optional file units.
 * @param aName Display name of the OBJ.
 * @param aParent Owning window.
 *
 * @return No value is returned by a constructor.
 */
//------------------------------------------------------------------------------
ObjSizeDialog::ObjSizeDialog(const ObjSize &aSize, const QString &aName, QWidget *aParent)
    : QDialog(aParent), mSize(aSize)
{
   setWindowTitle("Import OBJ");
   setMinimumWidth(540);
   setStyleSheet(R"(
      QDialog {background:#14161a;}
      QLabel, QCheckBox {color:#c7cbd3; font-size:13px;}
      QLabel#title {color:white; font-size:23px; font-weight:bold;}
      QLabel#badge {color:#ff873c; font-weight:bold; letter-spacing:1px;}
      QLabel#summary {background:#20242a; padding:12px; border-radius:6px; color:#f1f3f5;}
      QDoubleSpinBox, QComboBox, QPushButton {
         background:#262a31; color:#f7f7fa; border:1px solid #464c56; border-radius:5px; padding:7px;}
      QDoubleSpinBox {font-size:15px; font-weight:bold; padding-right:8px;}
      QComboBox QAbstractItemView {background:#262a31; color:white; selection-background-color:#b44b13;}
      QDoubleSpinBox:focus, QComboBox:focus, QPushButton:hover {border-color:#ff873c;}
      QDoubleSpinBox:disabled, QPushButton:disabled {color:#838892;}
      QPushButton {padding:8px 15px;}
      QPushButton#import:enabled {background:#d85610; border-color:#ff873c; color:white; font-weight:bold;}
   )");
   QVBoxLayout *tLayout = new QVBoxLayout(this);
   tLayout->setContentsMargins(24, 22, 24, 22);
   tLayout->setSpacing(12);
   QLabel *tTitle = new QLabel("Import OBJ");
   tTitle->setObjectName("title");
   tLayout->addWidget(tTitle);
   QLabel *tFile = new QLabel(fontMetrics().elidedText(aName, Qt::ElideMiddle, 455));
   tFile->setTextFormat(Qt::PlainText);
   tLayout->addWidget(tFile);

   QHBoxLayout *tRow = new QHBoxLayout;
   tRow->addWidget(new QLabel("Source units"));
   mUnits = new QComboBox;
   mUnits->addItem("Millimeters (mm)", "mm");
   mUnits->addItem("Centimeters (cm)", "cm");
   mUnits->addItem("Meters (m)", "m");
   mUnits->addItem("Inches (in)", "in");
   mUnits->addItem("Feet (ft)", "ft");
   tRow->addWidget(mUnits, 1);
   tLayout->addLayout(tRow);
   QLabel *tHint = new QLabel(mSize.mDeclared.isEmpty()
      ? QString("Estimated units (%1) from model size. Confirm before importing.").arg(mSize.suggested())
      : QString("File declares %1. Change the units to override the file.").arg(mSize.mDeclared));
   tHint->setWordWrap(true);
   tLayout->addWidget(tHint);
   tLayout->addSpacing(6);
   QLabel *tBadge = new QLabel("SOURCE AXES    /    PROPORTIONS LOCKED");
   tBadge->setObjectName("badge");
   tLayout->addWidget(tBadge);
   QGridLayout *tGrid = new QGridLayout;
   // Bind all three dimensions to one physical scale.
   for (int tI = 0; tI < 3; ++tI)
   {
      const QString tAxis = QString("XYZ").mid(tI, 1);
      QLabel *tLabel = new QLabel(tAxis);
      QDoubleSpinBox *tField = new QDoubleSpinBox;
      mAxis[tI] = tField;
      tField->setObjectName("size" + tAxis);
      tField->setAccessibleName(tAxis + " dimension in millimeters");
      tField->setButtonSymbols(QAbstractSpinBox::NoButtons);
      tField->setDecimals(4);
      tField->setRange(mSize.mExtent[tI] > 0 ? 0.0001 : 0, 1000000);
      tField->setSuffix(" mm");
      tField->setEnabled(mSize.mExtent[tI] > 0);
      tField->setKeyboardTracking(false);
      tField->setMinimumWidth(135);
      tField->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
      tGrid->addWidget(tLabel, 0, tI);
      tGrid->addWidget(tField, 1, tI);
      tGrid->setColumnStretch(tI, 1);
      connect(tField, static_cast<void (QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged),
              this, &ObjSizeDialog::dimensionChanged);
   }
   tLayout->addLayout(tGrid);
   tLayout->addWidget(new QLabel("Edit any axis to resize the whole model. Changing units resets the size."));
   mYUp = new QCheckBox("Y is up • rotate to Z for preview and 3MF export");
   mYUp->setObjectName("objYUp");
   mYUp->setToolTip("Suggested for tall Y-axis models. Clear to keep the original orientation.");
   tLayout->addWidget(mYUp);
   connect(mYUp, &QCheckBox::toggled, this, &ObjSizeDialog::refresh);
   mSummary = new QLabel;
   mSummary->setObjectName("summary");
   tLayout->addWidget(mSummary);
   QDialogButtonBox *tButtons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Reset);
   mImport = tButtons->addButton("Import OBJ", QDialogButtonBox::AcceptRole);
   mImport->setObjectName("import");
   mImport->setDefault(true);
   connect(tButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
   connect(tButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
   connect(tButtons->button(QDialogButtonBox::Reset), &QPushButton::clicked, this, &ObjSizeDialog::resetSize);
   connect(mUnits, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
           this, &ObjSizeDialog::unitChanged);
   tLayout->addWidget(tButtons);
   resetSize();
}

//------------------------------------------------------------------------------
/**
 * @brief Retrieve the exact uniform multiplier without rounding each axis.
 *
 * @details Use the same multiplier for every mesh in the file.
 *
 * @param None.
 *
 * @return Millimeters per original coordinate unit.
 */
//------------------------------------------------------------------------------
double ObjSizeDialog::scale() const
{
   return mScale;
}

//------------------------------------------------------------------------------
/**
 * @brief Read the orientation selected at import.
 * @details Forward the choice with the scale before the worker resumes.
 * @param None.
 * @return True for a quarter turn around the X axis.
 */
//------------------------------------------------------------------------------
bool ObjSizeDialog::yUp() const
{
   return mYUp->isChecked();
}

//------------------------------------------------------------------------------
/**
 * @brief Restore suggested units and the original physical proportions.
 *
 * @details Restore the initial sizing choice without changing the source geometry.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void ObjSizeDialog::resetSize()
{
   // Reflect the current state in the controls without recording another user edit.
   // An OBJ has no required up axis. Suggest a rotation only for tall solids.
   const QVector3D tSize = mSize.mExtent;
   mYUp->setChecked(tSize.x() > 0 && tSize.z() > 0 &&
                    tSize.y() > 1.5f * qMax(tSize.x(), tSize.z()));
   const QSignalBlocker tBlock(mUnits);
   mUnits->setCurrentIndex(mUnits->findData(mSize.suggested()));
   unitChanged();
}

//------------------------------------------------------------------------------
/**
 * @brief Reinterpret source coordinates in the newly selected unit.
 *
 * @details A selected unit establishes the physical length of one coordinate unit.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void ObjSizeDialog::unitChanged()
{
   mScale = ObjSize::factor(mUnits->currentData().toString());
   refresh();
}

//------------------------------------------------------------------------------
/**
 * @brief Recalculate all dimensions from the axis edited by the user.
 *
 * @details An edited dimension determines the scale for the other two axes.
 *
 * @param aLength Physical length in millimeters.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void ObjSizeDialog::dimensionChanged(double aLength)
{
   for (int tI = 0; tI < 3; ++tI)
   {
      if (sender() == mAxis[tI] && mSize.mExtent[tI] > 0)
      {
         mScale = aLength / mSize.mExtent[tI];
         refresh();
         break;
      }
   }
}

//------------------------------------------------------------------------------
/**
 * @brief Update the linked controls without feeding rounded values back.
 *
 * @details Block reciprocal widget updates to avoid accumulating rounding errors.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void ObjSizeDialog::refresh()
{
   bool tValid = std::isfinite(mScale) && mScale > 0;
   for (int tI = 0; tI < 3; ++tI)
   {
      // Reflect the current state in the controls without recording another user edit.
      const QSignalBlocker tBlock(mAxis[tI]);
      const double tLength = mSize.mExtent[tI] * mScale;
      mAxis[tI]->setValue(tLength);
      tValid = tValid && tLength <= mAxis[tI]->maximum() + 0.00005 && tLength >= mAxis[tI]->minimum() - 0.00005;
   }
   mImport->setEnabled(tValid);
   const double tPercent = 100 * mScale / ObjSize::factor(mUnits->currentData().toString());
   mSummary->setText(tValid ? QString("Scale %1%    •    Print height (Z) %2 mm")
                               .arg(tPercent, 0, 'g', 6)
                               .arg(mSize.mExtent[yUp() ? 1 : 2] * mScale, 0, 'g', 6)
                            : QString("Choose a size between 0.0001 and 1,000,000 mm on each nonzero axis."));
}
}
// UNCLASSIFIED

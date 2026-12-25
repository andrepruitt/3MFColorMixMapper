// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ObjSizeDialog.hpp */
#ifndef COLORMAPPER_OBJSIZEDIALOG_HPP
#define COLORMAPPER_OBJSIZEDIALOG_HPP

#include "ObjSize.hpp"
#include <QDialog>
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

namespace ColorMapper
{
class ObjSizeDialog final : public QDialog
{
public:
   //------------------------------------------------------------------------------
   /**
    * @brief Present source units and linked physical dimensions.
    *
    * @param aSize Raw bounds and optional file units.
    * @param aName Display name of the OBJ.
    * @param aParent Owning window.
    */
   //------------------------------------------------------------------------------
   ObjSizeDialog(const ObjSize &aSize, const QString &aName, QWidget *aParent);

   //------------------------------------------------------------------------------
   /**
    * @brief Retrieve the exact uniform multiplier without rounding each axis.
    *
    * @return Millimeters per original coordinate unit.
    */
   //------------------------------------------------------------------------------
   double scale() const;

private:
   const ObjSize mSize;
   QComboBox *mUnits;
   QDoubleSpinBox *mAxis[3];
   QLabel *mSummary;
   QPushButton *mImport;
   double mScale = 1;

   //------------------------------------------------------------------------------
   /** @brief Restore suggested units and the original physical proportions. */
   //------------------------------------------------------------------------------
   void resetSize();

   //------------------------------------------------------------------------------
   /** @brief Reinterpret source coordinates in the newly selected unit. */
   //------------------------------------------------------------------------------
   void unitChanged();

   //------------------------------------------------------------------------------
   /**
    * @brief Recalculate all dimensions from the axis edited by the user.
    *
    * @param aLength Physical length in millimeters.
    */
   //------------------------------------------------------------------------------
   void dimensionChanged(double aLength);

   //------------------------------------------------------------------------------
   /** @brief Update the linked controls without feeding rounded values back. */
   //------------------------------------------------------------------------------
   void refresh();
};
}
#endif
// UNCLASSIFIED

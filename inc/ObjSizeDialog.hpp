// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ObjSizeDialog.hpp
 * @brief Declare the interface to choose physical dimensions for an imported mesh.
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
#ifndef COLORMAPPER_OBJSIZEDIALOG_HPP
#define COLORMAPPER_OBJSIZEDIALOG_HPP

#include "ObjSize.hpp"
#include <QDialog>
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Choose physical dimensions for an imported mesh.
 *
 * @details All three dimensions share a scale factor. Updating one dimension must not recursively
 *    trigger changes in the others.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class ObjSizeDialog final : public QDialog
{
public:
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
   ObjSizeDialog(const ObjSize &aSize, const QString &aName, QWidget *aParent);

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
   double scale() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Report the chosen OBJ orientation.
    * @details Source dimensions remain in file order during scaling.
    * @param None.
    * @return True when the source Y direction becomes print height.
    */
   //------------------------------------------------------------------------------
   bool yUp() const;

private:
   const ObjSize mSize;
   QComboBox *mUnits;
   QCheckBox *mYUp;
   QDoubleSpinBox *mAxis[3];
   QLabel *mSummary;
   QPushButton *mImport;
   double mScale = 1;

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
   void resetSize();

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
   void unitChanged();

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
   void dimensionChanged(double aLength);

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
   void refresh();
};
}
#endif
// UNCLASSIFIED

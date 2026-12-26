// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file TargetPicker.hpp
 * @brief Declare the interface to choose the target printer and nozzle variant.
 * @date 2026-12-25
 *
 * @details Several presets can share one printer image. The selected variant supplies the exact
 *    catalog identifier stored with the profile.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_TARGETPICKER_HPP
#define COLORMAPPER_TARGETPICKER_HPP

#include "PrinterTarget.hpp"
#include <QDialog>
#include <QShowEvent>
#include <QComboBox>
#include <QSignalBlocker>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Choose a concrete PrusaSlicer preset independently of the filament rack.
 *
 * @details Several presets can share one printer image. The selected variant supplies the exact
 *    catalog identifier stored with the profile.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class TargetPicker : public QDialog
{
   QListWidget *mList;
   QPushButton *mApply;
   QLabel *mDetail;
   QComboBox *mNozzle;
   QString mSelected;
   bool mUnknownVariant;

   //------------------------------------------------------------------------------
   /**
    * @brief Update the available nozzle variants for a printer.
    *
    * @details Choosing a family changes the available nozzle variants.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void selectPrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh the description of the chosen preset.
    *
    * @details Use the exact preset ID to display the matching slot count and build height.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void describe();

   //------------------------------------------------------------------------------
   /**
    * @brief Limit the printer gallery to matching names.
    *
    * @details Filter the visible cards without rewriting their underlying catalog IDs.
    *
    * @param aText Search text used to narrow the printer catalog.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void filter(const QString &aText);

protected:
   //------------------------------------------------------------------------------
   /**
    * @brief Prepare the current selection when the dialog opens.
    *
    * @details Make the existing printer visible once the gallery has a viewport.
    *
    * @param aEvent Qt event being processed.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showEvent(QShowEvent *aEvent) override;

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize TargetPicker for selecting a printer and nozzle.
    *
    * @details Group nozzle variants by printer image so the user selects the machine first.
    *
    * @param aParent Owning Qt widget.
    * @param aOriginal Original project value.
    * @param aSelected Current selection.
    * @param aUnknownVariant Unrecognized variant from the file.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   TargetPicker(QWidget *aParent, const QString &aOriginal, const QString &aSelected, bool aUnknownVariant = false);

   //------------------------------------------------------------------------------
   /**
    * @brief Retain the printer settings from the original archive.
    *
    * @details The empty target instructs the writer to retain the original printer.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void keep();

   //------------------------------------------------------------------------------
   /**
    * @brief Read the selected target after the dialog is accepted.
    *
    * @details The selected variant identifies the export preset, including its nozzle size.
    *
    * @param None.
    *
    * @return Chosen preset ID for export.
    */
   //------------------------------------------------------------------------------
   QString selection() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_TARGETPICKER_HPP

// UNCLASSIFIED

// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file TargetPicker.hpp */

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
/** Choose a concrete PrusaSlicer preset independently of the filament rack. */
class TargetPicker : public QDialog
{
   QListWidget *mList;
   QPushButton *mApply;
   QLabel *mDetail;
   QComboBox *mNozzle;
   QString mSelected;
   bool mUnknownVariant;

   /**
    * Update the available nozzle variants for a printer.
    */
   void selectPrinter();

   /**
    * Refresh the description of the chosen preset.
    */
   void describe();

   /**
    * Limit the printer gallery to matching names.
    * @param aText Text to process.
    */
   void filter(const QString &aText);

protected:
   /**
    * Prepare the current selection when the dialog opens.
    * @param aEvent Qt event being processed.
    */
   void showEvent(QShowEvent *aEvent) override;

public:
   /**
    * Initialize TargetPicker for selecting a printer and nozzle.
    * @param aParent Owning Qt widget.
    * @param aOriginal Original project value.
    * @param aSelected Current selection.
    * @param aUnknownVariant Unrecognized variant from the file.
    */
   TargetPicker(QWidget *aParent, const QString &aOriginal, const QString &aSelected, bool aUnknownVariant = false);

   /**
    * Retain the printer settings from the original archive.
    */
   void keep();

   /**
    * @return Chosen preset ID for export.
    */
   QString selection() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_TARGETPICKER_HPP

// UNCLASSIFIED

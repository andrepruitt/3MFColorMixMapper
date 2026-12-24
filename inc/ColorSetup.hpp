// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file ColorSetup.hpp */

#ifndef COLORMAPPER_COLORSETUP_HPP
#define COLORMAPPER_COLORSETUP_HPP

#include "ColorRow.hpp"
#include "PrinterIcons.hpp"
#include <QComboBox>
#include <QInputDialog>
#include <QListWidget>
#include <QSignalBlocker>
#include <QColorDialog>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace ColorMapper
{
/** Stage both palettes together. No application state changes before Apply. */
class ColorSetup : public QDialog
{
   QMap<int, ColorRow *> mSources, mTools;
   QSpinBox *mCount;
   int mLargestTarget;
   int mLargestOverride;
   QLabel *mNotice;
   QLabel *mPaintNote;
   PrinterProfiles mDraft;
   QComboBox *mNames;
   QListWidget *mModels;
   QLineEdit *mSearch;
   QPushButton *mDelete;

   //------------------------------------------------------------------------------
   /**
    * @brief Switch only the printer column. The current 3MF edits stay in place.
    */
   //------------------------------------------------------------------------------
   void showPrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Validate visible spools before leaving the current printer.
    *
    * @return True if all visible slot edits were copied into the draft profile.
    */
   //------------------------------------------------------------------------------
   bool capture();

   //------------------------------------------------------------------------------
   /**
    * @brief Display the selected printer and its stored slot colors.
    *
    * @param aIndex Zero-based selection index.
    */
   //------------------------------------------------------------------------------
   void loadPrinter(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Keep list indices stable. A search must never change the active profile.
    *
    * @param aSearch Printer search text.
    */
   //------------------------------------------------------------------------------
   void filterPresets(const QString &aSearch);

   //------------------------------------------------------------------------------
   /**
    * @brief Adjust the slot count for the selected printer model.
    *
    * @param aIndex Zero-based selection index.
    */
   //------------------------------------------------------------------------------
   void choosePreset(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Prompt for a unique name and copy the edited printer.
    */
   //------------------------------------------------------------------------------
   void saveAs();

   //------------------------------------------------------------------------------
   /**
    * @brief Rename the current draft without changing the other printers.
    */
   //------------------------------------------------------------------------------
   void renamePrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Stage a name change or a new copy after validating the name.
    *
    * @param aCopy Whether to preserve the existing profile.
    */
   //------------------------------------------------------------------------------
   void namePrinter(bool aCopy);

   //------------------------------------------------------------------------------
   /**
    * @brief Ask before removing a printer and keep at least one profile.
    */
   //------------------------------------------------------------------------------
   void deletePrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Build one scrollable group of color editors.
    *
    * @param aBody Column contents.
    * @param aCaption Column heading.
    * @return Layout for one scrollable palette.
    */
   //------------------------------------------------------------------------------
   static QVBoxLayout *column(QHBoxLayout *aBody, const QString &aCaption);

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize visible slot editors after a tool count change.
    *
    * @param aCount Physical slot count.
    */
   //------------------------------------------------------------------------------
   void countChanged(int aCount);

   //------------------------------------------------------------------------------
   /**
    * @brief Validate both palettes and commit the dialog result.
    */
   //------------------------------------------------------------------------------
   void apply();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize ColorSetup for staging palette and profile changes.
    *
    * @param aParent Owning Qt widget.
    * @param aSource Editable source colors.
    * @param aFile Original source colors.
    * @param aProfiles Saved printers and active index.
    * @param aMap Source-to-destination assignments.
    * @param aEdits Per-leaf overrides.
    */
   //------------------------------------------------------------------------------
   ColorSetup(QWidget *aParent, const Palette &aSource, const Palette &aFile, const PrinterProfiles &aProfiles,
              const Mapping &aMap, const PartEdits &aEdits);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the source palette staged by the dialog.
    *
    * @return Staged colors indexed by source tool.
    */
   //------------------------------------------------------------------------------
   Palette sources() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the printer collection and its active index.
    *
    * @return Printer profiles and active selection.
    */
   //------------------------------------------------------------------------------
   const PrinterProfiles &profiles() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_COLORSETUP_HPP

// UNCLASSIFIED

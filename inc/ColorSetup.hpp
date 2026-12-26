// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ColorSetup.hpp
 * @brief Stage source colors and printer profiles in one dialog.
 * @date 2026-12-25
 *
 * @details The selected printer can change while the dialog is open. Capture the visible rows before
 *    replacing them with another rack.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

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
//------------------------------------------------------------------------------
/**
 * @brief Stage both palettes together.
 *
 * @details No application state changes before Apply.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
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
    * @brief Switch only the printer column.
    *
    * @details The current 3MF edits stay in place. Block name changes while refreshing the selected
    *    profile's visible slot values.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showPrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Validate visible spools before leaving the current printer.
    *
    * @details Validate active rows before copying them into the draft printer.
    *
    * @param None.
    *
    * @return True if all visible slot edits were copied into the draft profile.
    */
   //------------------------------------------------------------------------------
   bool capture();

   //------------------------------------------------------------------------------
   /**
    * @brief Display the selected printer and its stored slot colors.
    *
    * @details Preserve the current printer edits before swapping the visible palette.
    *
    * @param aIndex Zero-based selection index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void loadPrinter(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Keep list indices stable.
    *
    * @details A search must never change the active profile. Filtering limits the visible preset list
    *    without changing the configured spools.
    *
    * @param aSearch Printer search text.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void filterPresets(const QString &aSearch);

   //------------------------------------------------------------------------------
   /**
    * @brief Adjust the slot count for the selected printer model.
    *
    * @details A family with a known capacity supplies the proposed number of tools.
    *
    * @param aIndex Zero-based selection index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void choosePreset(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Prompt for a unique name and copy the edited printer.
    *
    * @details Use a separate record so the earlier name and rack remain available.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void saveAs();

   //------------------------------------------------------------------------------
   /**
    * @brief Rename the current draft without changing the other printers.
    *
    * @details Keep the active profile's settings while changing its lookup name.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void renamePrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Stage a name change or a new copy after validating the name.
    *
    * @details Check uniqueness against the other printers before applying the name.
    *
    * @param aCopy Whether to preserve the existing profile.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void namePrinter(bool aCopy);

   //------------------------------------------------------------------------------
   /**
    * @brief Ask before removing a printer and keep at least one profile.
    *
    * @details At least one profile must remain available to the comparison widget.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void deletePrinter();

   //------------------------------------------------------------------------------
   /**
    * @brief Build one scrollable group of color editors.
    *
    * @details Scrolling one palette need not move the other palette.
    *
    * @param aBody Column contents.
    * @param aCaption Column heading.
    *
    * @return Layout for one scrollable palette.
    */
   //------------------------------------------------------------------------------
   static QVBoxLayout *column(QHBoxLayout *aBody, const QString &aCaption);

   //------------------------------------------------------------------------------
   /**
    * @brief Synchronize visible slot editors after a tool count change.
    *
    * @details Hidden rows retain their colors for later expansion.
    *
    * @param aCount Physical slot count.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void countChanged(int aCount);

   //------------------------------------------------------------------------------
   /**
    * @brief Validate both palettes and commit the dialog result.
    *
    * @details Check source and destination entries before accepting the draft.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void apply();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize ColorSetup for staging palette and profile changes.
    *
    * @details The dialog works on a snapshot so canceling can abandon both palettes at once.
    *
    * @param aParent Owning Qt widget.
    * @param aSource Editable source colors.
    * @param aFile Original source colors.
    * @param aProfiles Saved printers and active index.
    * @param aMap Source-to-destination assignments.
    * @param aEdits Per-leaf overrides.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   ColorSetup(QWidget *aParent, const Palette &aSource, const Palette &aFile, const PrinterProfiles &aProfiles,
              const Mapping &aMap, const PartEdits &aEdits);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the source palette staged by the dialog.
    *
    * @details The source keys retain their file identifiers across edits.
    *
    * @param None.
    *
    * @return Staged colors indexed by source tool.
    */
   //------------------------------------------------------------------------------
   Palette sources() const;

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect the printer collection and its active index.
    *
    * @details The active index travels with the collection when the user accepts it.
    *
    * @param None.
    *
    * @return Printer profiles and active selection.
    */
   //------------------------------------------------------------------------------
   const PrinterProfiles &profiles() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_COLORSETUP_HPP

// UNCLASSIFIED

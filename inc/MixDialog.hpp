// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file MixDialog.hpp
 * @brief Declare the interface to edit virtual filament recipes.
 * @date 2026-12-25
 *
 * @details Component tools refer to physical slots. The order of the accepted recipes determines their
 *    destination numbers.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#ifndef COLORMAPPER_MIXDIALOG_HPP
#define COLORMAPPER_MIXDIALOG_HPP

#include "ColorMix.hpp"
#include "Studio.hpp"
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QSpinBox>

namespace ColorMapper
{
//------------------------------------------------------------------------------
/**
 * @brief Edit a project-local copy.
 *
 * @details Apply commits the entire dialog as one undo step.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class MixDialog : public QDialog
{
   Palette mRack;
   OpticalWeights mOpticalWeights;
   QJsonArray mRecipes;
   QComboBox *mList, *mMode;
   QComboBox *mTools[3];
   QSpinBox *mWeights[3];
   QLabel *mShares[3], *mSample, *mMessage;
   QPushButton *mAdd, *mRemove, *mApply;
   bool mLoading = false;

   //------------------------------------------------------------------------------
   /**
    * @brief Add an editable two-spool blend to the draft.
    *
    * @details Append after existing recipes so their destination numbers remain stable.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void appendMix();

   //------------------------------------------------------------------------------
   /**
    * @brief Remove the final virtual slot without shifting earlier IDs.
    *
    * @details Removing the last item avoids renumbering earlier entries.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void removeLast();

   //------------------------------------------------------------------------------
   /**
    * @brief Load a recipe into the component editors.
    *
    * @details Populate the editor from the selected recipe before accepting further changes.
    *
    * @param aIndex Zero-based selection index.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showMix(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild the selected recipe after component edits.
    *
    * @details Record the current ingredients against their physical slot numbers.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void updateRecipe();

   //------------------------------------------------------------------------------
   /**
    * @brief Update blend feedback and recipe editing controls.
    *
    * @details Invalid component combinations must not leave an apparently usable preview.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void refresh();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize MixDialog for editing virtual filaments.
    *
    * @details Keep recipe editing isolated until the dialog is accepted.
    *
    * @param aParent Owning Qt widget.
    * @param aRack Physical slot colors.
    * @param aRecipes Initial blend definitions.
    * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
    * @param aHeight Nominal layer height in millimeters.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   MixDialog(QWidget *aParent, const Palette &aRack, const QJsonArray &aRecipes,
             const OpticalWeights &aWeights = OpticalWeights(), double aHeight = 0);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the recipes staged by the virtual tool editor.
    *
    * @details The caller uses array order to determine each virtual destination.
    *
    * @param None.
    *
    * @return Staged virtual colors in printer order.
    */
   //------------------------------------------------------------------------------
   QJsonArray recipes() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_MIXDIALOG_HPP

// UNCLASSIFIED

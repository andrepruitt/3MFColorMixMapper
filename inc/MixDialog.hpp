// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
/** @file MixDialog.hpp */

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
/** Edit a project-local copy. Apply commits the entire dialog as one undo step. */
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
    */
   //------------------------------------------------------------------------------
   void appendMix();

   //------------------------------------------------------------------------------
   /**
    * @brief Remove the final virtual slot without shifting earlier IDs.
    */
   //------------------------------------------------------------------------------
   void removeLast();

   //------------------------------------------------------------------------------
   /**
    * @brief Load a recipe into the component editors.
    *
    * @param aIndex Zero-based selection index.
    */
   //------------------------------------------------------------------------------
   void showMix(int aIndex);

   //------------------------------------------------------------------------------
   /**
    * @brief Rebuild the selected recipe after component edits.
    */
   //------------------------------------------------------------------------------
   void updateRecipe();

   //------------------------------------------------------------------------------
   /**
    * @brief Update blend feedback and recipe editing controls.
    */
   //------------------------------------------------------------------------------
   void refresh();

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize MixDialog for editing virtual filaments.
    *
    * @param aParent Owning Qt widget.
    * @param aRack Physical slot colors.
    * @param aRecipes Initial blend definitions.
    * @param aWeights Relative visibility by physical slot. Missing entries have unit weight.
    * @param aHeight Nominal layer height in millimeters.
    */
   //------------------------------------------------------------------------------
   MixDialog(QWidget *aParent, const Palette &aRack, const QJsonArray &aRecipes,
             const OpticalWeights &aWeights = OpticalWeights(), double aHeight = 0);

   //------------------------------------------------------------------------------
   /**
    * @brief Read the recipes staged by the virtual tool editor.
    *
    * @return Staged virtual colors in printer order.
    */
   //------------------------------------------------------------------------------
   QJsonArray recipes() const;
};
} // namespace ColorMapper

#endif // COLORMAPPER_MIXDIALOG_HPP

// UNCLASSIFIED

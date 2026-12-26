// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file ColorSetup.cpp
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

#include "ColorSetup.hpp"

namespace ColorMapper
{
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
void ColorSetup::showPrinter()
{
   const PrinterProfile &tPrinter = mDraft.mPrinters.at(mDraft.mActive);
   mSearch->clear();
   // Reflect the current state in the controls without recording another user edit.
   QSignalBlocker tBlock(mNames);
   mNames->clear();
   for (const PrinterProfile &tItem : mDraft.mPrinters)
   {
      mNames->addItem(tItem.mName);
   }
   mNames->setCurrentIndex(mDraft.mActive);
   mDelete->setEnabled(mDraft.mPrinters.size() > 1);
   for (int tI : mTools.keys())
   {
      mTools.value(tI)->load(tPrinter.mColors.value(tI));
   }
   mCount->setValue(tPrinter.mCount);
   for (int tI = 0; tI < printerPresets().size(); ++tI)
   {
      if (tPrinter.mPreset == printerPresets().at(tI).mKey)
      {
         mModels->setCurrentRow(tI);
      }
   }
}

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
bool ColorSetup::capture()
{
   for (int tI = 1; tI <= mCount->value(); ++tI)
   {
      if (!mTools.value(tI)->check())
      {
         return false;
      }
   }
   PrinterProfile &tItem = mDraft.mPrinters[mDraft.mActive];
   tItem.mCount = mCount->value();
   tItem.mPreset = printerPresets().at(mModels->currentRow()).mKey;
   for (int tI : mTools.keys())
   {
      if (mTools.value(tI)->color().isValid())
      {
         tItem.mColors[tI] = mTools.value(tI)->color();
      }
   }
   return true;
}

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
void ColorSetup::loadPrinter(int aIndex)
{
   if (aIndex < 0 || aIndex == mDraft.mActive)
   {
      return;
   }
   if (!capture())
   {
      // Reflect the current state in the controls without recording another user edit.
      QSignalBlocker tBlock(mNames);
      mNames->setCurrentIndex(mDraft.mActive);
      return;
   }
   mDraft.mActive = aIndex;
   showPrinter();
}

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
void ColorSetup::filterPresets(const QString &aSearch)
{
   const QStringList tWords = aSearch.simplified().split(' ');
   QSignalBlocker tGuard(mModels);
   for (int tI = 0; tI < mModels->count(); ++tI)
   {
      QListWidgetItem *tItem = mModels->item(tI);
      const PrinterPreset &tPreset = printerPresets().at(tI);
      QString tText = tItem->text();
      if (tText.startsWith("Creality K2"))
      {
         tText += " K2 Pro K2 Plus K2 SE";
      }
      bool tShow = true;
      for (const QString &tWord : tWords)
      {
         bool tNumber = false;
         const int tCount = tWord.toInt(&tNumber);
         tShow &= (tNumber && tCount == tPreset.mCount) ||
                  (tNumber ? tText.contains(QRegularExpression("\\b" + tWord + "\\b"))
                           : tText.contains(tWord, Qt::CaseInsensitive));
      }
      tItem->setHidden(!tShow);
   }
   if (mModels->currentItem() && !mModels->currentItem()->isHidden())
   {
      mModels->scrollToItem(mModels->currentItem());
   }
}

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
void ColorSetup::choosePreset(int aIndex)
{
   if (aIndex > 0)
   {
      mCount->setValue(printerPresets().at(aIndex).mCount);
   }
}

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
void ColorSetup::saveAs()
{
   namePrinter(true);
}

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
void ColorSetup::renamePrinter()
{
   namePrinter(false);
}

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
void ColorSetup::namePrinter(bool aCopy)
{
   const PrinterProfile tOriginal = mDraft.mPrinters.at(mDraft.mActive);
   bool tOk = false;
   QString tName = QInputDialog::getText(this, aCopy ? "Save profile as" : "Rename profile", "Printer name",
                                         QLineEdit::Normal, aCopy ? QString() : tOriginal.mName, &tOk)
                       .trimmed();
   if (!tOk)
   {
      return;
   }
   if (tName.isEmpty() || tName.size() > 64 || mDraft.contains(tName, aCopy ? -1 : mDraft.mActive))
   {
      QMessageBox::warning(this, "Printer name", "Use a unique name of 1 to 64 characters.");
      return;
   }
   if (aCopy)
   {
      // The edited fields go to the copy. Leave the previous record intact.
      if (!capture())
      {
         return;
      }
      const PrinterProfile tCopy = mDraft.mPrinters.at(mDraft.mActive);
      mDraft.mPrinters[mDraft.mActive] = tOriginal;
      mDraft.mPrinters.append(tCopy);
      mDraft.mActive = mDraft.mPrinters.size() - 1;
   }
   mDraft.mPrinters[mDraft.mActive].mName = tName;
   if (aCopy)
   {
      showPrinter();
   }
   else
   {
      mNames->setItemText(mDraft.mActive, tName);
   }
}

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
void ColorSetup::deletePrinter()
{
   if (mDraft.mPrinters.size() > 1 &&
       QMessageBox::question(this, "Delete printer profile?",
                             "Remove the selected profile when you apply these changes?",
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
   {
      mDraft.mPrinters.removeAt(mDraft.mActive);
      mDraft.mActive = 0;
      showPrinter();
   }
}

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
QVBoxLayout *ColorSetup::column(QHBoxLayout *aBody, const QString &aCaption)
{
   QVBoxLayout *tColumn = new QVBoxLayout;
   aBody->addLayout(tColumn, 1);
   tColumn->addWidget(new QLabel(aCaption));
   QScrollArea *tScroll = new QScrollArea;
   tScroll->setWidgetResizable(true);
   tScroll->setFrameShape(QFrame::NoFrame);
   QWidget *tList = new QWidget;
   tScroll->setWidget(tList);
   tColumn->addWidget(tScroll, 1);
   QVBoxLayout *tRows = new QVBoxLayout(tList);
   tRows->setContentsMargins(4, 6, 4, 6);
   tRows->setSpacing(2);
   tRows->setAlignment(Qt::AlignTop);
   return tRows;
}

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
void ColorSetup::countChanged(int aCount)
{
   if (mModels->currentRow() > 0 && printerPresets().at(mModels->currentRow()).mCount != aCount)
   {
      mModels->setCurrentRow(0);
   }
   for (int tI = 1; tI <= mTools.size(); ++tI)
   {
      mTools.value(tI)->setVisible(tI <= aCount);
   }
   mPaintNote->setVisible(aCount > 16);
   QStringList tWarnings;
   if (mLargestTarget > aCount)
   {
      tWarnings << "Mappings to removed tools will need new destinations.";
   }
   if (mLargestOverride > aCount)
   {
      tWarnings << "Parts on removed tools will follow their source again.";
   }
   mNotice->setText(tWarnings.join(" "));
   mNotice->setVisible(!tWarnings.isEmpty());
}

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
void ColorSetup::apply()
{
   for (ColorRow *tRow : mSources)
   {
      if (!tRow->check())
      {
         return;
      }
   }
   if (!mNotice->text().isEmpty() &&
       QMessageBox::question(this, "Reduce printer tools?", mNotice->text() + "\n\nApply this change?",
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
   {
      return;
   }
   if (capture())
   {
      accept();
   }
}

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
ColorSetup::ColorSetup(QWidget *aParent, const Palette &aSource, const Palette &aFile, const PrinterProfiles &aProfiles,
                       const Mapping &aMap, const PartEdits &aEdits)
    : QDialog(aParent), mLargestTarget(0), mLargestOverride(0), mDraft(aProfiles)
{
   setWindowTitle("Colors and printer tools");
   const PrinterProfile &tCurrent = aProfiles.mPrinters.at(aProfiles.mActive);
   const Palette &tAPrinter = tCurrent.mColors;
   const int tACount = tCurrent.mCount;
   resize(1150, 725);
   setStyleSheet(R"(
      QWidget { color:#f4f4f5; background:#16171a; font-size:14px; }
      QScrollArea QWidget { background:#202125; }
      QListWidget { border:none; background:#202125; outline:none; }
      QListWidget::item { padding:0px 5px; border:1px solid transparent; border-radius:6px; }
      QListWidget::item:selected { border-color:#ff7626; background:#442b1c; color:white; }
      QListWidget::item:hover { background:#393c42; }
      QComboBox QAbstractItemView { background:#252629; color:white; selection-background-color:#a94808; }
      QLineEdit,QSpinBox,QComboBox { background:#111216; border:1px solid #48494b; border-radius:6px;
                           font-weight:bold; padding:7px; }
      QLineEdit:focus,QSpinBox:focus { border-color:#ff7626; }
      QPushButton { padding:7px 10px; border:1px solid #515257; border-radius:6px; }
      QPushButton:hover { border-color:#ff7626; }
      QPushButton#apply { background:#d95300; border-color:#ff7626; font-weight:bold; }
      QLabel#notice { color:#ffac6a; }
    )");
   // Separate printer management from the two color columns.
   QVBoxLayout *tLayout = new QVBoxLayout(this);
   tLayout->setContentsMargins(20, 18, 20, 18);
   tLayout->setSpacing(14);
   QHBoxLayout *tHeader = new QHBoxLayout;
   tLayout->addLayout(tHeader);
   tHeader->addWidget(new QLabel("<span style='font-size:22px'><b>Colors &amp; tools</b></span>"));
   tHeader->addSpacing(14);
   mNames = new QComboBox;
   mNames->setObjectName("profiles");
   mNames->setAccessibleName("Saved printer profiles");
   mNames->setMinimumWidth(145);
   mNames->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
   tHeader->addWidget(mNames, 1);
   QPushButton *tSave = new QPushButton("Save as…");
   QPushButton *tRename = new QPushButton("Rename");
   mDelete = new QPushButton("Delete");
   tHeader->addWidget(tSave);
   tHeader->addWidget(tRename);
   tHeader->addWidget(mDelete);
   tHeader->addSpacing(12);
   connect(tSave, &QPushButton::clicked, this, &ColorSetup::saveAs);
   connect(tRename, &QPushButton::clicked, this, &ColorSetup::renamePrinter);
   connect(mDelete, &QPushButton::clicked, this, &ColorSetup::deletePrinter);
   tHeader->addWidget(new QLabel("Filament slots"));
   mCount = new QSpinBox;
   mCount->setAccessibleName("Filament slots");
   mCount->setRange(1, Project::MaxTools);
   mCount->setValue(tACount);
   mCount->setButtonSymbols(QAbstractSpinBox::NoButtons);
   mCount->setAlignment(Qt::AlignCenter);
   mCount->setFixedWidth(58);
   QPushButton *tLess = new QPushButton("−");
   QPushButton *tMore = new QPushButton("+");
   tLess->setAccessibleName("Remove a printer tool");
   tMore->setAccessibleName("Add a printer tool");
   tLess->setAutoDefault(false);
   tMore->setAutoDefault(false);
   connect(tLess, &QPushButton::clicked, mCount, &QSpinBox::stepDown);
   connect(tMore, &QPushButton::clicked, mCount, &QSpinBox::stepUp);
   tHeader->addWidget(tLess);
   tHeader->addWidget(mCount);
   tHeader->addWidget(tMore);
   tLayout->addWidget(new QLabel("Choose a preset for the slot count. Click a swatch or paste a hex code. Use Save as "
                                 "to create a separate printer."));
   QHBoxLayout *tBody = new QHBoxLayout;
   tBody->setSpacing(16);
   tLayout->addLayout(tBody, 1);
   QVBoxLayout *tPicker = new QVBoxLayout;
   tBody->addLayout(tPicker);
   tPicker->addWidget(new QLabel("<b>Printer presets</b> &nbsp; · &nbsp; Slots"));
   // Filter the preset list independently of the names of saved profiles.
   mSearch = new QLineEdit;
   mSearch->setPlaceholderText("Search model or slots, e.g. H3C 9");
   mSearch->setAccessibleName("Filter printer presets");
   mSearch->setObjectName("presetSearch");
   mSearch->setClearButtonEnabled(true);
   tPicker->addWidget(mSearch);
   mModels = new QListWidget;
   mModels->setObjectName("presets");
   mModels->setAccessibleName("Printer presets");
   mModels->setIconSize(QSize(63, 34));
   mModels->setMinimumWidth(344);
   mModels->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
   for (const PrinterPreset &tModel : printerPresets())
   {
      QListWidgetItem *tItem = new QListWidgetItem(printerIcon(tModel), QString::fromUtf8(tModel.mLabel), mModels);
      tItem->setToolTip(tItem->text());
      tItem->setData(Qt::AccessibleTextRole,
                     tItem->text() + (tModel.mCount ? QString(", %1 slots").arg(tModel.mCount) : QString()));
   }
   connect(mSearch, &QLineEdit::textChanged, this, &ColorSetup::filterPresets);
   tPicker->addWidget(mModels, 1);
   mPaintNote = new QLabel("Painting with T17–T36 requires a slicer that reads Prusa painting version 2.");
   mPaintNote->setWordWrap(true);
   mPaintNote->setStyleSheet("color:#ffbd79;");
   tLayout->addWidget(mPaintNote);
   QVBoxLayout *tLeft = column(tBody, "<b>Original model</b> &nbsp; · &nbsp; This project");
   QVBoxLayout *tRight = column(tBody, "<b>Loaded filaments</b> &nbsp; · &nbsp; Saved on this computer");
   if (aSource.isEmpty())
   {
      tLeft->addWidget(new QLabel("Open a model to edit its source colors."));
   }
   // Build source rows from actual IDs, including sources beyond the physical rack.
   for (int tI : aSource.keys())
   {
      mSources[tI] = new ColorRow(QString("Source %1").arg(tI), aSource.value(tI), aFile.value(tI), true);
      tLeft->addWidget(mSources[tI]);
   }
   for (int tI : tAPrinter.keys())
   {
      mTools[tI] = new ColorRow(QString("T%1").arg(tI), tAPrinter.value(tI), tAPrinter.value(tI));
      tRight->addWidget(mTools[tI]);
   }
   // Record the highest assignment that a smaller rack could invalidate.
   for (int tTarget : aMap)
   {
      if (tTarget <= aProfiles.mPrinters.at(aProfiles.mActive).mCount)
      {
         mLargestTarget = qMax(mLargestTarget, tTarget);
      }
   }
   for (int tTarget : aEdits)
   {
      if (tTarget <= aProfiles.mPrinters.at(aProfiles.mActive).mCount)
      {
         mLargestOverride = qMax(mLargestOverride, tTarget);
      }
   }
   mNotice = new QLabel;
   mNotice->setObjectName("notice");
   mNotice->setWordWrap(true);
   tLayout->addWidget(mNotice);
   showPrinter();
   countChanged(tACount);
   connect(mNames, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
           &ColorSetup::loadPrinter);
   connect(mModels, &QListWidget::currentRowChanged, this, &ColorSetup::choosePreset);
   connect(mCount, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, &ColorSetup::countChanged);
   // Keep acceptance separate from editing so Cancel can discard the draft.
   QHBoxLayout *tFooter = new QHBoxLayout;
   tLayout->addLayout(tFooter);
   tFooter->addWidget(
       new QLabel("Apply saves all profile changes. Cancel discards them. Source colors stay with this project."));
   tFooter->addStretch();
   QPushButton *tCancel = new QPushButton("Cancel");
   QPushButton *tApply = new QPushButton("Apply");
   tApply->setObjectName("apply");
   tApply->setDefault(true);
   tFooter->addWidget(tCancel);
   tFooter->addWidget(tApply);
   connect(tApply, &QPushButton::clicked, this, &ColorSetup::apply);
   connect(tCancel, &QPushButton::clicked, this, &QDialog::reject);
}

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
Palette ColorSetup::sources() const
{
   Palette tResult;
   for (int tI : mSources.keys())
   {
      tResult[tI] = mSources.value(tI)->color();
   }
   return tResult;
}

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
const PrinterProfiles &ColorSetup::profiles() const
{
   return mDraft;
}
} // namespace ColorMapper

// UNCLASSIFIED

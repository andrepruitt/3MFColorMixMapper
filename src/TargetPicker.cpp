// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file TargetPicker.cpp
 * @brief Choose the target printer and nozzle variant.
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

#include "TargetPicker.hpp"

namespace ColorMapper
{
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
void TargetPicker::selectPrinter()
{
   // Reflect the current state in the controls without recording another user edit.
   QSignalBlocker tBlock(mNozzle);
   mNozzle->clear();
   if (mList->currentItem())
   {
      const QStringList tNames = mList->currentItem()->data(Qt::UserRole).toStringList();
      for (const QString &tName : tNames)
      {
         const QString tVariant = PrinterTarget::settings(tName).value("printer_variant").toString();
         mNozzle->addItem(tVariant + " mm", tName);
         if (tVariant == "HF0.4" && tName.contains("INDX"))
         {
            mNozzle->setCurrentIndex(mNozzle->count() - 1);
         }
      }
      const int tIndex = mNozzle->findData(mSelected);
      if (tIndex >= 0)
      {
         mNozzle->setCurrentIndex(mUnknownVariant ? -1 : tIndex);
      }
   }
   mNozzle->setEnabled(mNozzle->count() > 1 || (mNozzle->count() && mNozzle->currentIndex() < 0));
   describe();
}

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
void TargetPicker::describe()
{
   const QString tName = selection();
   mApply->setEnabled(!tName.isEmpty());
   const QJsonObject tMachine = PrinterTarget::settings(tName);
   const QString tDetails = QString("%1\nFilament slots   %2     •     Maximum height   %3 mm")
                                .arg(tName)
                                .arg(PrinterTarget::count(tName))
                                .arg(tMachine.value("max_print_height").toString());
   mDetail->setText(tName.isEmpty() ? "Select a printer and nozzle variant." : tDetails);
}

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
void TargetPicker::filter(const QString &aText)
{
   bool tVisible = false;
   for (int tI = 0; tI < mList->count(); ++tI)
   {
      QListWidgetItem *tItem = mList->item(tI);
      const bool tMatch = tItem->data(Qt::UserRole + 1).toString().contains(aText.trimmed(), Qt::CaseInsensitive);
      tItem->setHidden(!tMatch);
      tVisible |= tMatch;
   }
   if (mList->currentItem() && mList->currentItem()->isHidden())
   {
      mList->setCurrentRow(-1);
   }
   mList->scrollToTop();
   describe();
   if (!tVisible)
   {
      mDetail->setText("No matching PrusaSlicer preset. Try another model or nozzle size.");
   }
}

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
void TargetPicker::showEvent(QShowEvent *aEvent)
{
   QDialog::showEvent(aEvent);
   if (mList->currentItem())
   {
      mList->doItemsLayout();
      mList->scrollToItem(mList->currentItem(), QAbstractItemView::PositionAtCenter);
   }
}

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
TargetPicker::TargetPicker(QWidget *aParent, const QString &aOriginal, const QString &aSelected, bool aUnknownVariant)
    : QDialog(aParent), mUnknownVariant(aUnknownVariant)
{
   setWindowTitle("Target printer for the mapped 3MF");
   resize(862, 682);
   mSelected = aSelected;
   setStyleSheet("QDialog{background:#191b20;} QLabel{color:#e4e8ee;font-size:13px;}"
                 "QComboBox,QLineEdit,QPushButton{border:1px solid #494e56;background:#292d35;"
                 "color:white;padding:8px;border-radius:6px;font-size:13px;}"
                 "QPushButton:hover{border-color:#ff8933;} QPushButton:disabled{color:#92979f;}"
                 "QPushButton#use:enabled{background:#ff8337;color:#17191c;font-weight:bold;}"
                 "QComboBox QAbstractItemView{color:white;background:#292d35;}");
   QVBoxLayout *tLayout = new QVBoxLayout(this);
   tLayout->setContentsMargins(20, 16, 20, 16);
   tLayout->setSpacing(10);
   QLabel *tTitle = new QLabel("Choose the target printer");
   tTitle->setStyleSheet("font-size:21px;font-weight:bold;");
   tLayout->addWidget(tTitle);
   QLabel *tOriginal = new QLabel("Original printer   •   " + aOriginal);
   tOriginal->setTextFormat(Qt::PlainText);
   tOriginal->setWordWrap(true);
   tLayout->addWidget(tOriginal);
   // Filter printer families before choosing a nozzle variant.
   QLineEdit *tSearch = new QLineEdit;
   tSearch->setPlaceholderText("Search by manufacturer, model or slot count");
   tSearch->setClearButtonEnabled(true);
   tLayout->addWidget(tSearch);
   mList = new QListWidget;
   mList->setViewMode(QListView::IconMode);
   mList->setMovement(QListView::Static);
   mList->setResizeMode(QListView::Adjust);
   mList->setSelectionMode(QAbstractItemView::SingleSelection);
   mList->setWordWrap(true);
   mList->setIconSize(QSize(134, 92));
   mList->setSpacing(5);
   mList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
   mList->setStyleSheet(
       "QListWidget{background:#202124;border:0;}"
       "QListWidget::item{background:#f6f7f9;color:#17212b;border:2px solid #f6f7f9;border-radius:9px;}"
       "QListWidget::item:hover{border-color:#ff9e55;}"
       "QListWidget::item:selected{background:#ffe4cf;color:#171717;border:4px solid #ff781e;}");
   tLayout->addWidget(mList, 1);
   const QJsonObject tCatalog = PrinterTarget::catalog();
   // Group variants that share an image into one printer card.
   QMap<QString, QStringList> tGroups;
   for (const QString &tName : tCatalog.keys())
   {
      const QString tPriority = tName.contains("INDX") ? "0" : tName.contains("Prusa") ? "1" : "2";
      tGroups[tPriority + PrinterTarget::image(tName)].append(tName);
   }
   for (const QStringList &tNames : tGroups)
   {
      const QString tName = tNames.first();
      const QString tVendor = tCatalog.value(tName).toObject().value("vendor").toString();
      QString tLabel = tName;
      tLabel.remove("Original ").remove(" nozzle").replace("Input Shaper", "IS");
      tLabel.remove(QRegularExpression(" *[(]?(HF)?0[.][0-9]+( mm)?[)]?$"));
      if (tVendor == "QIDITechnology")
      {
         tLabel.prepend("QIDI ");
      }
      const QString tCount =
          QString("%1 slot%2").arg(PrinterTarget::count(tName)).arg(PrinterTarget::count(tName) == 1 ? "" : "s");
      QListWidgetItem *tItem = new QListWidgetItem(QIcon(PrinterTarget::image(tName)), tLabel + "\n" + tCount, mList);
      tItem->setSizeHint(QSize(186, 166));
      tItem->setTextAlignment(Qt::AlignCenter);
      tItem->setData(Qt::UserRole, tNames);
      tItem->setData(Qt::UserRole + 1, tVendor + " " + tLabel + " " + tCount);
      tItem->setToolTip(tNames.join("\n"));
      if (tNames.contains(aSelected))
      {
         tItem->setText("✓  " + tLabel + "\nCurrent  •  " + tCount);
         mList->setCurrentItem(tItem, QItemSelectionModel::ClearAndSelect);
      }
   }
   mDetail = new QLabel;
   mDetail->setTextFormat(Qt::PlainText);
   mDetail->setMinimumHeight(46);
   QHBoxLayout *tChoice = new QHBoxLayout;
   mNozzle = new QComboBox;
   mNozzle->setMinimumWidth(138);
   tChoice->addWidget(mDetail, 1);
   tChoice->addWidget(new QLabel("Nozzle"));
   tChoice->addWidget(mNozzle);
   tLayout->addLayout(tChoice);
   QLabel *tNote = new QLabel("This profile remembers the printer and nozzle for future exports. Keep original clears "
                              "the saved choice. Check settings in PrusaSlicer before slicing.");
   tNote->setWordWrap(true);
   tLayout->addWidget(tNote);
   QDialogButtonBox *tButtons = new QDialogButtonBox(QDialogButtonBox::Cancel);
   QPushButton *tKeep = tButtons->addButton("Keep original", QDialogButtonBox::ResetRole);
   mApply = tButtons->addButton("Use printer", QDialogButtonBox::AcceptRole);
   mApply->setObjectName("use");
   tLayout->addWidget(tButtons);
   connect(tButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
   // Connect acceptance after constructing the list and variant controls.
   connect(tButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
   connect(tKeep, &QPushButton::clicked, this, &TargetPicker::keep);
   connect(tSearch, &QLineEdit::textChanged, this, &TargetPicker::filter);
   connect(mList, &QListWidget::currentItemChanged, this, &TargetPicker::selectPrinter);
   connect(mList, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
   connect(mNozzle, &QComboBox::currentTextChanged, this, &TargetPicker::describe);
   selectPrinter();
   tSearch->setFocus();
}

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
void TargetPicker::keep()
{
   mList->setCurrentRow(-1);
   accept();
}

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
QString TargetPicker::selection() const
{
   return mList->currentItem() ? mNozzle->currentData().toString() : QString();
}
} // namespace ColorMapper

// UNCLASSIFIED

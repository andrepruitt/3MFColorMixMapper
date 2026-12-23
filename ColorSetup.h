#pragma once

#include "PrinterIcons.h"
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

/** A staged RGB edit. An absent source color can stay unknown. */
class ColorRow : public QWidget
{
  QColor mInitial;
  QPushButton *mSwatch;
  QLineEdit *mHex;
  QString mLabel;
  QPushButton *mRevert;

  void pick()
  {
    QColor tNew = QColorDialog::getColor(color().isValid() ? color() : QColor(Qt::white),
                                         window(), mLabel,
                                         QColorDialog::DontUseNativeDialog);
    if (tNew.isValid())
      mHex->setText(tNew.name().toUpper());
  }

  void refresh()
  {
    QColor tColor = color();
    mSwatch->setText(tColor.isValid() ? "" : "?");
    mSwatch->setStyleSheet(QString("background:%1;border:1px solid #777;border-radius:7px;")
                               .arg(tColor.isValid() ? tColor.name() : "#27292c"));
    mHex->setStyleSheet(valid() ? "" : "border:1px solid #ff684b;");
  }

  void restore()
  {
    mHex->setText(mInitial.isValid() ? mInitial.name().toUpper() : QString());
  }

public:
  ColorRow(const QString &aLabel, const QColor &aColor, const QColor &aInitial,
           bool aSource = false)
      : mInitial(aInitial), mLabel(aLabel)
  {
    QHBoxLayout *tRow = new QHBoxLayout(this);
    tRow->setContentsMargins(6,4,6,4);
    tRow->setSpacing(10);
    QLabel *tName = new QLabel(aLabel);
    tName->setMinimumWidth(82);
    tRow->addWidget(tName);
    mSwatch = new QPushButton;
    mSwatch->setFixedSize(55,34);
    mSwatch->setToolTip("Pick a color for " + aLabel);
    mSwatch->setAccessibleName(mSwatch->toolTip());
    mSwatch->setCursor(Qt::PointingHandCursor);
    tRow->addWidget(mSwatch);
    mHex = new QLineEdit;
    mHex->setAccessibleName(aLabel + " RGB hex");
    mHex->setObjectName(aLabel);
    mHex->setPlaceholderText("Unknown");
    mHex->setText(aColor.isValid() ? aColor.name().toUpper() : QString());
    mHex->setMinimumWidth(100);
    tRow->addWidget(mHex,1);
    mRevert = new QPushButton("Reset");
    mRevert->setToolTip(mInitial.isValid() ? "Restore " + mInitial.name().toUpper()
                                          : "Restore unknown color");
    if (aSource && mInitial.isValid())
    {
      mRevert->setText("Use original");
      QPixmap tSample(16,16);
      tSample.fill(mInitial);
      mRevert->setIcon(QIcon(tSample));
      mRevert->setToolTip("Use the author's color " + mInitial.name().toUpper());
    }
    tRow->addWidget(mRevert);
    connect(mSwatch, &QPushButton::clicked, this, &ColorRow::pick);
    connect(mHex, &QLineEdit::textChanged, this, &ColorRow::refresh);
    connect(mRevert, &QPushButton::clicked, this, &ColorRow::restore);
    refresh();
  }

  void load(const QColor &aColor)
  {
    mInitial = aColor;
    mRevert->setToolTip("Restore " + aColor.name().toUpper());
    restore();
  }

  QColor color() const
  {
    static const QRegularExpression tPattern("^#?([0-9a-fA-F]{6})$");
    QRegularExpressionMatch tMatch = tPattern.match(mHex->text().trimmed());
    return tMatch.hasMatch() ? QColor("#" + tMatch.captured(1)) : QColor();
  }

  bool valid() const
  {
    return color().isValid() || (!mInitial.isValid() && mHex->text().trimmed().isEmpty());
  }

  bool check()
  {
    if (!valid())
    {
      mHex->setFocus();
      mHex->selectAll();
      QMessageBox::warning(this, "Check color",
                           mLabel + " needs six hexadecimal digits, for example #FA6831.");
      return false;
    }
    return true;
  }
};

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

  /** Switch only the printer column. The current 3MF edits stay in place. */
  void showPrinter()
  {
    const PrinterProfile &tPrinter = mDraft.printers.at(mDraft.active);
    mSearch->clear();
    QSignalBlocker tBlock(mNames);
    mNames->clear();
    for (const PrinterProfile &tItem : mDraft.printers)
      mNames->addItem(tItem.name);
    mNames->setCurrentIndex(mDraft.active);
    mDelete->setEnabled(mDraft.printers.size() > 1);
    for (int i : mTools.keys())
      mTools.value(i)->load(tPrinter.colors.value(i));
    mCount->setValue(tPrinter.count);
    for (int i = 0; i < printerPresets().size(); ++i)
      if (tPrinter.preset == printerPresets().at(i).key)
        mModels->setCurrentRow(i);
  }

  bool capture()
  {
    for (int i = 1; i <= mCount->value(); ++i)
      if (!mTools.value(i)->check())
        return false;
    PrinterProfile &tItem = mDraft.printers[mDraft.active];
    tItem.count = mCount->value();
    tItem.preset = printerPresets().at(mModels->currentRow()).key;
    for (int i : mTools.keys())
      if (mTools.value(i)->color().isValid())
        tItem.colors[i] = mTools.value(i)->color();
    return true;
  }

  void loadPrinter(int aIndex)
  {
    if (aIndex < 0 || aIndex == mDraft.active)
      return;
    if (!capture())
    {
      QSignalBlocker tBlock(mNames);
      mNames->setCurrentIndex(mDraft.active);
      return;
    }
    mDraft.active = aIndex;
    showPrinter();
  }

  /** Keep list indices stable. A search must never change the active profile. */
  void filterPresets(const QString &aSearch)
  {
    const QStringList tWords = aSearch.simplified().split(' ');
    QSignalBlocker tGuard(mModels);
    for (int i = 0; i < mModels->count(); ++i)
    {
      QListWidgetItem *tItem = mModels->item(i);
      const PrinterPreset &tPreset = printerPresets().at(i);
      QString tText = tItem->text();
      if (tText.startsWith("Creality K2"))
        tText += " K2 Pro K2 Plus K2 SE";
      bool tShow = true;
      for (const QString &tWord : tWords)
      {
        bool tNumber = false;
        const int tCount = tWord.toInt(&tNumber);
        tShow &= (tNumber && tCount == tPreset.count) ||
                 (tNumber ? tText.contains(QRegularExpression("\\b" + tWord + "\\b"))
                          : tText.contains(tWord,Qt::CaseInsensitive));
      }
      tItem->setHidden(!tShow);
    }
    if (mModels->currentItem() && !mModels->currentItem()->isHidden())
      mModels->scrollToItem(mModels->currentItem());
  }

  void choosePreset(int aIndex)
  {
    if (aIndex > 0)
      mCount->setValue(printerPresets().at(aIndex).count);
  }

  void saveAs() { namePrinter(true); }
  void renamePrinter() { namePrinter(false); }

  void namePrinter(bool aCopy)
  {
    const PrinterProfile tOriginal = mDraft.printers.at(mDraft.active);
    bool tOk = false;
    QString tName = QInputDialog::getText(this, aCopy ? "Save profile as" : "Rename profile",
        "Printer name", QLineEdit::Normal, aCopy ? QString() : tOriginal.name, &tOk).trimmed();
    if (!tOk)
      return;
    if (tName.isEmpty() || tName.size() > 64 || mDraft.contains(tName, aCopy ? -1 : mDraft.active))
    {
      QMessageBox::warning(this, "Printer name", "Use a unique name of 1 to 64 characters.");
      return;
    }
    if (aCopy)
    {
      // The edited fields go to the copy. Leave the previous record intact.
      if (!capture())
        return;
      const PrinterProfile tCopy = mDraft.printers.at(mDraft.active);
      mDraft.printers[mDraft.active] = tOriginal;
      mDraft.printers.append(tCopy);
      mDraft.active = mDraft.printers.size()-1;
    }
    mDraft.printers[mDraft.active].name = tName;
    if (aCopy)
      showPrinter();
    else
      mNames->setItemText(mDraft.active, tName);
  }

  void deletePrinter()
  {
    if (mDraft.printers.size() > 1 &&
        QMessageBox::question(this, "Delete printer profile?",
            "Remove the selected profile when you apply these changes?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
    {
      mDraft.printers.removeAt(mDraft.active);
      mDraft.active = 0;
      showPrinter();
    }
  }

  static QVBoxLayout *column(QHBoxLayout *aBody, const QString &aCaption)
  {
    QVBoxLayout *tColumn = new QVBoxLayout;
    aBody->addLayout(tColumn,1);
    tColumn->addWidget(new QLabel(aCaption));
    QScrollArea *tScroll = new QScrollArea;
    tScroll->setWidgetResizable(true);
    tScroll->setFrameShape(QFrame::NoFrame);
    QWidget *tList = new QWidget;
    tScroll->setWidget(tList);
    tColumn->addWidget(tScroll,1);
    QVBoxLayout *tRows = new QVBoxLayout(tList);
    tRows->setContentsMargins(4,6,4,6);
    tRows->setSpacing(2);
    tRows->setAlignment(Qt::AlignTop);
    return tRows;
  }

  void countChanged(int aCount)
  {
    if (mModels->currentRow() > 0 &&
        printerPresets().at(mModels->currentRow()).count != aCount)
      mModels->setCurrentRow(0);
    for (int i = 1; i <= mTools.size(); ++i)
      mTools.value(i)->setVisible(i <= aCount);
    mPaintNote->setVisible(aCount > 16);
    QStringList tWarnings;
    if (mLargestTarget > aCount)
      tWarnings << "Mappings to removed tools will need new destinations.";
    if (mLargestOverride > aCount)
      tWarnings << "Parts on removed tools will follow their source again.";
    mNotice->setText(tWarnings.join(" "));
    mNotice->setVisible(!tWarnings.isEmpty());
  }

  void apply()
  {
    for (ColorRow *tRow : mSources)
      if (!tRow->check())
        return;
    if (!mNotice->text().isEmpty() &&
        QMessageBox::question(this, "Reduce printer tools?",
            mNotice->text() + "\n\nApply this change?", QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No) != QMessageBox::Yes)
      return;
    if (capture())
      accept();
  }

public:
  ColorSetup(QWidget *aParent, const Palette &aSource, const Palette &aFile,
             const PrinterProfiles &aProfiles, const Mapping &aMap, const PartEdits &aEdits)
      : QDialog(aParent), mLargestTarget(0), mLargestOverride(0), mDraft(aProfiles)
  {
    setWindowTitle("Colors and printer tools");
    const PrinterProfile &tCurrent = aProfiles.printers.at(aProfiles.active);
    const Palette &aPrinter = tCurrent.colors;
    const int aCount = tCurrent.count;
    resize(1150,725);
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
    QVBoxLayout *tLayout = new QVBoxLayout(this);
    tLayout->setContentsMargins(20,18,20,18);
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
    tHeader->addWidget(mNames,1);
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
    mCount->setRange(1,Project::MaxTools);
    mCount->setValue(aCount);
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
    tLayout->addWidget(new QLabel("Choose a preset for the slot count. Click a swatch or paste a hex code. Use Save as to create a separate printer."));
    QHBoxLayout *tBody = new QHBoxLayout;
    tBody->setSpacing(16);
    tLayout->addLayout(tBody,1);
    QVBoxLayout *tPicker = new QVBoxLayout;
    tBody->addLayout(tPicker);
    tPicker->addWidget(new QLabel("<b>Printer presets</b> &nbsp; · &nbsp; Slots"));
    mSearch = new QLineEdit;
    mSearch->setPlaceholderText("Search model or slots, e.g. H3C 9");
    mSearch->setAccessibleName("Filter printer presets");
    mSearch->setObjectName("presetSearch");
    mSearch->setClearButtonEnabled(true);
    tPicker->addWidget(mSearch);
    mModels = new QListWidget;
    mModels->setObjectName("presets");
    mModels->setAccessibleName("Printer presets");
    mModels->setIconSize(QSize(63,34));
    mModels->setMinimumWidth(344);
    mModels->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    for (const PrinterPreset &tModel : printerPresets())
    {
      QListWidgetItem *tItem = new QListWidgetItem(printerIcon(tModel),
                                                   QString::fromUtf8(tModel.label), mModels);
      tItem->setToolTip(tItem->text());
      tItem->setData(Qt::AccessibleTextRole, tItem->text() + (tModel.count
                     ? QString(", %1 slots").arg(tModel.count) : QString()));
    }
    connect(mSearch,&QLineEdit::textChanged,this,&ColorSetup::filterPresets);
    tPicker->addWidget(mModels,1);
    mPaintNote = new QLabel("Painting with T17–T36 requires a slicer that reads Prusa painting version 2.");
    mPaintNote->setWordWrap(true);
    mPaintNote->setStyleSheet("color:#ffbd79;");
    tLayout->addWidget(mPaintNote);
    QVBoxLayout *tLeft = column(tBody, "<b>Original 3MF</b> &nbsp; · &nbsp; This project");
    QVBoxLayout *tRight = column(tBody, "<b>Loaded filaments</b> &nbsp; · &nbsp; Saved on this computer");
    if (aSource.isEmpty())
      tLeft->addWidget(new QLabel("Open a 3MF to edit its source colors."));
    for (int i : aSource.keys())
    {
      mSources[i] = new ColorRow(QString("Source %1").arg(i), aSource.value(i), aFile.value(i), true);
      tLeft->addWidget(mSources[i]);
    }
    for (int i : aPrinter.keys())
    {
      mTools[i] = new ColorRow(QString("T%1").arg(i), aPrinter.value(i), aPrinter.value(i));
      tRight->addWidget(mTools[i]);
    }
    for (int tTarget : aMap)
      if (tTarget <= aProfiles.printers.at(aProfiles.active).count)
        mLargestTarget = qMax(mLargestTarget,tTarget);
    for (int tTarget : aEdits)
      if (tTarget <= aProfiles.printers.at(aProfiles.active).count)
        mLargestOverride = qMax(mLargestOverride,tTarget);
    mNotice = new QLabel;
    mNotice->setObjectName("notice");
    mNotice->setWordWrap(true);
    tLayout->addWidget(mNotice);
    showPrinter();
    countChanged(aCount);
    connect(mNames, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &ColorSetup::loadPrinter);
    connect(mModels, &QListWidget::currentRowChanged, this, &ColorSetup::choosePreset);
    connect(mCount, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged),
            this, &ColorSetup::countChanged);
    QHBoxLayout *tFooter = new QHBoxLayout;
    tLayout->addLayout(tFooter);
    tFooter->addWidget(new QLabel("Apply saves all profile changes. Cancel discards them. Source colors stay with this project."));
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

  Palette sources() const
  {
    Palette tResult;
    for (int i : mSources.keys())
      tResult[i] = mSources.value(i)->color();
    return tResult;
  }

  const PrinterProfiles &profiles() const { return mDraft; }
};

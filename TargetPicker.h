#pragma once
#include "PrinterTarget.h"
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

/** Choose a concrete PrusaSlicer preset independently of the filament rack. */
class TargetPicker : public QDialog
{
  QListWidget *mList;
  QPushButton *mApply;
  QLabel *mDetail;
  QComboBox *mNozzle;
  QString mSelected;
  bool mUnknownVariant;

  void selectPrinter()
  {
    QSignalBlocker tBlock(mNozzle);
    mNozzle->clear();
    if (mList->currentItem())
    {
      const QStringList tNames = mList->currentItem()->data(Qt::UserRole).toStringList();
      for (const QString &tName : tNames)
      {
        const QString tVariant = PrinterTarget::settings(tName).value("printer_variant").toString();
        mNozzle->addItem(tVariant + " mm",tName);
        if (tVariant == "HF0.4" && tName.contains("INDX"))
          mNozzle->setCurrentIndex(mNozzle->count()-1);
      }
      const int tIndex = mNozzle->findData(mSelected);
      if (tIndex >= 0)
        mNozzle->setCurrentIndex(mUnknownVariant ? -1 : tIndex);
    }
    mNozzle->setEnabled(mNozzle->count() > 1 || (mNozzle->count() && mNozzle->currentIndex() < 0));
    describe();
  }

  void describe()
  {
    const QString tName = selection();
    mApply->setEnabled(!tName.isEmpty());
    const QJsonObject tMachine = PrinterTarget::settings(tName);
    const QString tDetails = QString("%1\nFilament slots   %2     •     Maximum height   %3 mm")
        .arg(tName).arg(PrinterTarget::count(tName))
        .arg(tMachine.value("max_print_height").toString());
    mDetail->setText(tName.isEmpty() ? "Select a printer and nozzle variant." : tDetails);
  }

  void filter(const QString &aText)
  {
    bool tVisible = false;
    for (int i = 0; i < mList->count(); ++i)
    {
      QListWidgetItem *tItem = mList->item(i);
      const bool tMatch = tItem->data(Qt::UserRole+1).toString().contains(aText.trimmed(),Qt::CaseInsensitive);
      tItem->setHidden(!tMatch);
      tVisible |= tMatch;
    }
    if (mList->currentItem() && mList->currentItem()->isHidden())
      mList->setCurrentRow(-1);
    mList->scrollToTop();
    describe();
    if (!tVisible)
      mDetail->setText("No matching PrusaSlicer preset. Try another model or nozzle size.");
  }

protected:
  void showEvent(QShowEvent *aEvent) override
  {
    QDialog::showEvent(aEvent);
    if (mList->currentItem())
    {
      mList->doItemsLayout();
      mList->scrollToItem(mList->currentItem(),QAbstractItemView::PositionAtCenter);
    }
  }

public:
  TargetPicker(QWidget *aParent, const QString &aOriginal, const QString &aSelected,
               bool aUnknownVariant = false)
      : QDialog(aParent), mUnknownVariant(aUnknownVariant)
  {
    setWindowTitle("Target printer for the mapped 3MF");
    resize(862,682);
    mSelected = aSelected;
    setStyleSheet("QDialog{background:#191b20;} QLabel{color:#e4e8ee;font-size:13px;}"
        "QComboBox,QLineEdit,QPushButton{border:1px solid #494e56;background:#292d35;"
        "color:white;padding:8px;border-radius:6px;font-size:13px;}"
        "QPushButton:hover{border-color:#ff8933;} QPushButton:disabled{color:#92979f;}"
        "QPushButton#use:enabled{background:#ff8337;color:#17191c;font-weight:bold;}"
        "QComboBox QAbstractItemView{color:white;background:#292d35;}");
    QVBoxLayout *tLayout = new QVBoxLayout(this);
    tLayout->setContentsMargins(20,16,20,16);
    tLayout->setSpacing(10);
    QLabel *tTitle = new QLabel("Choose the target printer");
    tTitle->setStyleSheet("font-size:21px;font-weight:bold;");
    tLayout->addWidget(tTitle);
    QLabel *tOriginal = new QLabel("Original printer   •   " + aOriginal);
    tOriginal->setTextFormat(Qt::PlainText);
    tOriginal->setWordWrap(true);
    tLayout->addWidget(tOriginal);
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
    mList->setIconSize(QSize(134,92));
    mList->setSpacing(5);
    mList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    mList->setStyleSheet("QListWidget{background:#202124;border:0;}"
        "QListWidget::item{background:#f6f7f9;color:#17212b;border:2px solid #f6f7f9;border-radius:9px;}"
        "QListWidget::item:hover{border-color:#ff9e55;}"
        "QListWidget::item:selected{background:#ffe4cf;color:#171717;border:4px solid #ff781e;}");
    tLayout->addWidget(mList,1);
    const QJsonObject tCatalog = PrinterTarget::catalog();
    QMap<QString,QStringList> tGroups;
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
      tLabel.remove("Original ").remove(" nozzle").replace("Input Shaper","IS");
      tLabel.remove(QRegularExpression(" *[(]?(HF)?0[.][0-9]+( mm)?[)]?$"));
      if (tVendor == "QIDITechnology")
        tLabel.prepend("QIDI ");
      const QString tCount = QString("%1 slot%2").arg(PrinterTarget::count(tName))
          .arg(PrinterTarget::count(tName) == 1 ? "" : "s");
      QListWidgetItem *tItem = new QListWidgetItem(QIcon(PrinterTarget::image(tName)),
                                                   tLabel + "\n" + tCount,mList);
      tItem->setSizeHint(QSize(186,166));
      tItem->setTextAlignment(Qt::AlignCenter);
      tItem->setData(Qt::UserRole,tNames);
      tItem->setData(Qt::UserRole+1,tVendor + " " + tLabel + " " + tCount);
      tItem->setToolTip(tNames.join("\n"));
      if (tNames.contains(aSelected))
      {
        tItem->setText("✓  " + tLabel + "\nCurrent  •  " + tCount);
        mList->setCurrentItem(tItem,QItemSelectionModel::ClearAndSelect);
      }
    }
    mDetail = new QLabel;
    mDetail->setTextFormat(Qt::PlainText);
    mDetail->setMinimumHeight(46);
    QHBoxLayout *tChoice = new QHBoxLayout;
    mNozzle = new QComboBox;
    mNozzle->setMinimumWidth(138);
    tChoice->addWidget(mDetail,1);
    tChoice->addWidget(new QLabel("Nozzle"));
    tChoice->addWidget(mNozzle);
    tLayout->addLayout(tChoice);
    QLabel *tNote = new QLabel("This profile remembers the printer and nozzle for future exports. Keep original clears the saved choice. Check settings in PrusaSlicer before slicing.");
    tNote->setWordWrap(true);
    tLayout->addWidget(tNote);
    QDialogButtonBox *tButtons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    QPushButton *tKeep = tButtons->addButton("Keep original",QDialogButtonBox::ResetRole);
    mApply = tButtons->addButton("Use printer",QDialogButtonBox::AcceptRole);
    mApply->setObjectName("use");
    tLayout->addWidget(tButtons);
    connect(tButtons,&QDialogButtonBox::accepted,this,&QDialog::accept);
    connect(tButtons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(tKeep,&QPushButton::clicked,this,&TargetPicker::keep);
    connect(tSearch,&QLineEdit::textChanged,this,&TargetPicker::filter);
    connect(mList,&QListWidget::currentItemChanged,this,&TargetPicker::selectPrinter);
    connect(mList,&QListWidget::itemDoubleClicked,this,&QDialog::accept);
    connect(mNozzle,&QComboBox::currentTextChanged,this,&TargetPicker::describe);
    selectPrinter();
    tSearch->setFocus();
  }

  void keep()
  {
    mList->setCurrentRow(-1);
    accept();
  }

  QString selection() const
  {
    return mList->currentItem() ? mNozzle->currentData().toString() : QString();
  }
};

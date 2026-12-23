#pragma once
#include "ColorMix.h"
#include "Studio.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QSpinBox>


/** Edit a project-local copy. Apply commits the entire dialog as one undo step. */
class MixDialog : public QDialog
{
  Palette mRack;
  QJsonArray mRecipes;
  QComboBox *mList, *mMode;
  QComboBox *mTools[3];
  QSpinBox *mWeights[3];
  QLabel *mShares[3], *mSample, *mMessage;
  QPushButton *mAdd, *mRemove, *mApply;
  bool mLoading = false;

  void appendMix()
  {
    const QJsonArray tParts{QJsonObject{{"extruder",1},{"ratio",0.5}},
                            QJsonObject{{"extruder",2},{"ratio",0.5}}};
    mRecipes.append(QJsonObject{{"kind","fullspectrum"},{"components",tParts}});
    mList->addItem(QString("V%1").arg(mRecipes.size()));
    mList->setCurrentIndex(mRecipes.size()-1);
  }

  void removeLast()
  {
    const int tIndex = mList->currentIndex();
    if (tIndex >= 0 && tIndex == mRecipes.size()-1)
    {
      mRecipes.removeAt(tIndex);
      mList->removeItem(tIndex);
    }
  }

  void showMix(int aIndex)
  {
    mLoading = true;
    const QJsonObject tMix = mRecipes.at(aIndex).toObject();
    const QJsonArray tParts = tMix.value("components").toArray();
    const bool tGradient = ColorMix::gradient(tMix);
    mMode->setCurrentIndex(tGradient ? 1 : 0);
    bool tCustom = tGradient && (tParts.size() > 3 || tMix.contains("minz") || tMix.contains("maxz"));
    for (int i = 0; tGradient && i < tParts.size(); ++i)
      tCustom |= tParts.at(i).toObject().value("position").toDouble() != double(i)/(tParts.size()-1);
    mMode->setEnabled(aIndex >= 0 && !tCustom);
    mRemove->setEnabled(aIndex >= 0 && aIndex == mRecipes.size()-1);
    for (int i = 0; i < 3; ++i)
    {
      const QJsonObject tPart = tParts.at(i).toObject();
      mTools[i]->setCurrentIndex(mTools[i]->findData(tPart.value("extruder").toInt()));
      mTools[i]->setEnabled(aIndex >= 0 && !tCustom);
      mWeights[i]->setValue(qRound(100*tPart.value("ratio").toDouble(0.5)));
    }
    mLoading = false;
    refresh();
  }

  void updateRecipe()
  {
    const int tIndex = mList->currentIndex();
    if (mLoading || tIndex < 0)
      return;
    const bool tGradient = mMode->currentIndex() == 1;
    const int tCount = mTools[2]->currentData().toInt() ? 3 : 2;
    double tTotal = 0;
    for (int i = 0; i < tCount; ++i)
      tTotal += mWeights[i]->value();
    QJsonArray tParts;
    for (int i = 0; i < tCount; ++i)
    {
      QJsonObject tPart{{"extruder",mTools[i]->currentData().toInt()}};
      if (tGradient)
        tPart["position"] = double(i)/(tCount-1);
      else
        tPart["ratio"] = mWeights[i]->value()/tTotal;
      tParts.append(tPart);
    }
    mRecipes[tIndex] = QJsonObject{{"kind",tGradient ? "gradient" : "fullspectrum"},
                                   {"components",tParts}};
    refresh();
  }

  void refresh()
  {
    const int tIndex = mList->currentIndex();
    const bool tValid = ColorMix::valid(mRecipes,mRack.size());
    const QJsonObject tMix = mRecipes.at(tIndex).toObject();
    const QJsonArray tParts = tMix.value("components").toArray();
    const bool tGradient = ColorMix::gradient(tMix);
    const bool tLocked = tGradient && !mMode->isEnabled();
    mList->setEnabled(tValid && tIndex >= 0);
    mAdd->setEnabled(tValid && mRack.size()+mRecipes.size() < Project::MaxDestinations);
    mApply->setEnabled(tValid);
    double tTotal = 0;
    for (const QJsonValue &tPart : tParts)
      tTotal += tPart.toObject().value("ratio").toDouble();
    for (int i = 0; i < 3; ++i)
    {
      mWeights[i]->setEnabled(!tGradient && i < tParts.size());
      const QJsonObject tPart = tParts.at(i).toObject();
      mShares[i]->setText(i >= tParts.size() ? QString() : tGradient
          ? QString("%1% Z").arg(100*tPart.value("position").toDouble(),0,'f',0)
          : QString("%1%").arg(100*tPart.value("ratio").toDouble()/tTotal,0,'f',1));
    }
    mSample->clear();
    mSample->setToolTip(QString());
    mList->setToolTip(QString());
    if (tIndex >= 0)
    {
      const QColor tColor = ColorMix::preview(tMix,mRack);
      const QIcon tIcon = Studio::sphere(tColor);
      mSample->setPixmap(tIcon.pixmap(64,64));
      const QString tTip = Studio::mixTip(tMix,mRack,tIndex+1,mRack.size()+tIndex+1,tColor);
      mSample->setToolTip(tTip);
      mList->setToolTip(tTip);
      mList->setItemData(tIndex,tTip,Qt::ToolTipRole);
      mList->setItemIcon(tIndex,tIcon);
      mList->setItemText(tIndex,QString("V%1   ·   T%2   ·   %3")
          .arg(tIndex+1).arg(mRack.size()+tIndex+1).arg(tColor.name().toUpper()));
    }
    mMessage->setText(!tValid ? "Select at least two different spools. Each blend input must be unique."
        : tIndex < 0 ? "Add a recipe to create a virtual extruder."
        : tLocked ? QString("Preserving all %1 gradient stops. Edit the gradient in PrusaSlicer.").arg(tParts.size())
        : tGradient ? "Stops are spaced evenly from bottom to top."
        : "Weights are relative. For example, 2 and 1 give 66.7% and 33.3%.");
  }

public:
  MixDialog(QWidget *aParent, const Palette &aRack, const QJsonArray &aRecipes)
      : QDialog(aParent), mRack(aRack), mRecipes(aRecipes)
  {
    setWindowTitle("Prusa ColorMix");
    setMinimumWidth(520);
    setStyleSheet(R"(
      QWidget { color:#f4f4f5; background:#16171a; font-size:14px; }
      QSpinBox,QComboBox { background:#232428; border:1px solid #515257; border-radius:6px;
                          font-weight:bold; padding:7px; }
      QComboBox QAbstractItemView { background:#252629; color:white; selection-background-color:#a94808; }
      QPushButton { padding:7px 10px; border:1px solid #515257; border-radius:6px; }
      QPushButton:hover, QSpinBox:focus, QComboBox:focus { border-color:#ff7626; }
      QPushButton#apply:enabled { background:#d95300; border-color:#ff7626; font-weight:bold; }
      QWidget:disabled { color:#91939a; }
    )");
    QGridLayout *tGrid = new QGridLayout(this);
    tGrid->setContentsMargins(22,20,22,20);
    tGrid->setSpacing(12);
    tGrid->addWidget(new QLabel("<b>ColorMix &nbsp; / &nbsp; Virtual extruders</b>"),0,0,1,4);
    mList = new QComboBox;
    mList->setMinimumWidth(220);
    mAdd = new QPushButton("+ Add");
    mRemove = new QPushButton("Remove last");
    mRemove->setToolTip("Select the last recipe to remove it. Affected parts will follow their source.");
    tGrid->addWidget(mList,1,0,1,2);
    tGrid->addWidget(mAdd,1,2);
    tGrid->addWidget(mRemove,1,3);
    mMode = new QComboBox;
    mMode->addItems({"Layer blend","Height gradient"});
    tGrid->addWidget(mMode,2,0,1,2);
    mSample = new QLabel;
    mSample->setFixedSize(68,68);
    mSample->setAlignment(Qt::AlignCenter);
    tGrid->addWidget(mSample,2,2,1,2,Qt::AlignCenter);
    tGrid->addWidget(new QLabel("Physical spool"),3,0,1,2);
    tGrid->addWidget(new QLabel("Weight"),3,2);
    tGrid->addWidget(new QLabel("Share / Z"),3,3);
    for (int i = 0; i < 3; ++i)
    {
      mTools[i] = new QComboBox;
      if (i == 2)
        mTools[i]->addItem("None",0);
      for (int j = 1; j <= mRack.size(); ++j)
        mTools[i]->addItem(Studio::sphere(mRack.value(j)),
            QString("T%1   %2").arg(j).arg(Studio::colorName(mRack.value(j))),j);
      mWeights[i] = new QSpinBox;
      mWeights[i]->setRange(1,100);
      mShares[i] = new QLabel;
      tGrid->addWidget(mTools[i],4+i,0,1,2);
      tGrid->addWidget(mWeights[i],4+i,2);
      tGrid->addWidget(mShares[i],4+i,3);
      connect(mTools[i],QOverload<int>::of(&QComboBox::currentIndexChanged),this,&MixDialog::updateRecipe);
      connect(mWeights[i],QOverload<int>::of(&QSpinBox::valueChanged),this,&MixDialog::updateRecipe);
    }
    mMessage = new QLabel;
    mMessage->setWordWrap(true);
    tGrid->addWidget(mMessage,7,0,1,4);
    QLabel *tHint = new QLabel("Preview colors are estimates. Gradients show one average color. "
        "Recipes are saved with this plate in the mapped 3MF.");
    tHint->setWordWrap(true);
    tHint->setStyleSheet("color:#adb6c2");
    tGrid->addWidget(tHint,8,0,1,4);
    QDialogButtonBox *tButtons = new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    mApply = tButtons->button(QDialogButtonBox::Ok);
    mApply->setObjectName("apply");
    mApply->setText("Apply");
    mApply->setDefault(true);
    tGrid->addWidget(tButtons,9,0,1,4);
    connect(tButtons,&QDialogButtonBox::accepted,this,&QDialog::accept);
    connect(tButtons,&QDialogButtonBox::rejected,this,&QDialog::reject);
    connect(mMode,QOverload<int>::of(&QComboBox::currentIndexChanged),this,&MixDialog::updateRecipe);
    connect(mAdd,&QPushButton::clicked,this,&MixDialog::appendMix);
    connect(mRemove,&QPushButton::clicked,this,&MixDialog::removeLast);
    for (int i = 0; i < mRecipes.size(); ++i)
    {
      const QJsonObject tMix = mRecipes.at(i).toObject();
      const QColor tColor = ColorMix::preview(tMix,mRack);
      mList->addItem(Studio::sphere(tColor),
                     QString("V%1   ·   T%2").arg(i+1).arg(mRack.size()+i+1));
      mList->setItemData(i,Studio::mixTip(tMix,mRack,i+1,mRack.size()+i+1,tColor),Qt::ToolTipRole);
    }
    connect(mList,QOverload<int>::of(&QComboBox::currentIndexChanged),this,&MixDialog::showMix);
    if (mRecipes.isEmpty())
      appendMix();
    else
      showMix(0);
  }

  QJsonArray recipes() const { return mRecipes; }
};

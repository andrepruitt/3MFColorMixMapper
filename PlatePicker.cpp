#include "PlatePicker.h"
#include "Comparison.h"
#include "StudioImport.h"
#include <QBuffer>
#include <QDialog>
#include <QImageReader>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QThread>
#include <QVBoxLayout>
#include <memory>

namespace
{
enum Role { Number = Qt::UserRole, Name, Count, Picture, Complete };

/** Limit both compressed-project expansion and decoded pixels. Never extract
 * files to disk or ask a platform plugin to open an arbitrary URL. */
QImage embedded(zip_t *aZip, const QString &aName)
{
  zip_stat_t tStat;
  if (zip_stat(aZip,aName.toUtf8().constData(),ZIP_FL_NOCASE,&tStat) != 0 ||
      !tStat.size || tStat.size > 8*1024*1024)
    return QImage();
  std::unique_ptr<zip_file_t,decltype(&zip_fclose)> tFile(
      zip_fopen_index(aZip,tStat.index,0),zip_fclose);
  QByteArray tBytes(int(tStat.size),Qt::Uninitialized);
  char tEnd;
  if (!tFile || zip_fread(tFile.get(),tBytes.data(),tStat.size) != tBytes.size() ||
      zip_fread(tFile.get(),&tEnd,1) != 0 || zip_fclose(tFile.release()) != 0)
    return QImage();
  QBuffer tBuffer(&tBytes);
  tBuffer.open(QIODevice::ReadOnly);
  const QByteArray tFormat = QImageReader::imageFormat(&tBuffer);
  if (tFormat != "png" && tFormat != "jpeg")
    return QImage();
  QImageReader tReader(&tBuffer,tFormat);
  const QSize tSize = tReader.size();
  if (tSize.isEmpty() || tSize.width() > 4096 || tSize.height() > 4096 ||
      qint64(tSize.width())*tSize.height() > 8*1024*1024)
    return QImage();
  if (tSize.width() > 480 || tSize.height() > 300)
    tReader.setScaledSize(tSize.scaled(480,300,Qt::KeepAspectRatio));
  return tReader.read();
}

/** One worker keeps peak mesh memory independent of plate count. Deliver
 * embedded images first and release each fallback mesh before loading another. */
class ThumbnailWorker final : public QThread, private LoadProgress
{
  Q_OBJECT
  const QString mPath;
  const QMap<int,QStringList> mImages;
  struct Stop {};
  void report(int, const QString &) override
  {
    if (isInterruptionRequested())
      throw Stop();
  }

  void run() override
  {
    try
    {
      std::unique_ptr<zip_t,decltype(&zip_discard)> tZip(
          zip_open(mPath.toUtf8().constData(),ZIP_RDONLY,nullptr),zip_discard);
      QList<int> tMissing;
      for (int i : mImages.keys())
      {
        if (isInterruptionRequested())
          return;
        QImage tImage;
        if (tZip)
        {
          const QStringList tPaths = mImages.value(i);
          for (const QString &tName : tPaths)
          {
            tImage = embedded(tZip.get(),tName);
            if (!tImage.isNull())
              break;
          }
        }
        if (tImage.isNull())
          tMissing.append(i);
        else
          emit ready(i,tImage);
      }
      for (int i : tMissing)
      {
        if (isInterruptionRequested())
          return;
        QImage tImage;
        try
        {
          Project tPlate;
          if (tZip && StudioImport::read(tZip.get(),tPlate,this,i))
          {
            tPlate.scene.read(tPlate.convertedModel,tPlate.convertedParts,this);
            tImage = Comparison::thumbnail(tPlate.scene,tPlate.previewColors());
          }
        }
        catch (const std::exception &)
        {
          // A damaged plate must not prevent selection of another one.
        }
        emit ready(i,tImage);
      }
    }
    catch (const Stop &) {}
    catch (const std::exception &) {} // The picker remains usable on resource failure.
  }

public:
  explicit ThumbnailWorker(const Project &aProject)
      : mPath(aProject.path), mImages(aProject.plateImages) {}
  ~ThumbnailWorker() override
  {
    requestInterruption();
    wait();
  }
signals:
  void ready(int aPlate, const QImage &aImage);
};

class PlateTile final : public QStyledItemDelegate
{
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
  {
    return QSize(264,220);
  }
  void paint(QPainter *p, const QStyleOptionViewItem &aOption, const QModelIndex &aIndex) const override
  {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setRenderHint(QPainter::SmoothPixmapTransform);
    const bool tSelected = aOption.state & QStyle::State_Selected;
    const QRect tCard = aOption.rect.adjusted(5,5,-5,-5);
    const QRect tArt(tCard.x()+7,tCard.y()+6,tCard.width()-14,148);
    QLinearGradient tBackground(tCard.topLeft(),tCard.bottomLeft());
    tBackground.setColorAt(0,QColor("#16181c"));
    tBackground.setColorAt(.72,QColor("#303338"));
    tBackground.setColorAt(.74,QColor("#222428"));
    p->setPen(QPen(tSelected ? QColor("#ff761c") : QColor("#45484d"),tSelected ? 2 : 1));
    p->setBrush(tBackground);
    p->drawRoundedRect(tCard,10,10);
    const QImage tImage = aIndex.data(Picture).value<QImage>();
    if (tImage.isNull())
    {
      p->setPen(QColor("#b6bac2"));
      p->drawText(tArt,Qt::AlignCenter,aIndex.data(Complete).toBool()
                  ? "Preview unavailable" : "Loading preview…");
    }
    else
    {
      QRect tFit(QPoint(),tImage.size().scaled(tArt.size(),Qt::KeepAspectRatio));
      tFit.moveCenter(tArt.center());
      p->drawImage(tFit,tImage);
    }
    QFont tFont = aOption.font;
    tFont.setPixelSize(15);
    tFont.setBold(true);
    p->setFont(tFont);
    p->setPen(tSelected ? QColor("#ff883d") : QColor("#ffffff"));
    const int tCount = aIndex.data(Count).toInt();
    QRect tLine = tCard.adjusted(14,158,-14,-30);
    p->drawText(tLine,Qt::AlignVCenter|Qt::AlignLeft,QString("Plate %1").arg(aIndex.data(Number).toInt()));
    tFont.setPixelSize(13);
    tFont.setBold(false);
    p->setFont(tFont);
    p->setPen(QColor("#c4c7ce"));
    p->drawText(tLine,Qt::AlignVCenter|Qt::AlignRight,
                tCount == 1 ? QString("1 instance") : QString("%1 instances").arg(tCount));
    p->drawText(tLine.translated(0,21),Qt::AlignVCenter|Qt::AlignLeft,
                p->fontMetrics().elidedText(aIndex.data(Name).toString(),Qt::ElideRight,tLine.width()));
    p->restore();
  }
};

class PlatePicker final : public QDialog
{
  QListWidget *mList;
  QMap<int,QListWidgetItem *> mItems;
  ThumbnailWorker mWorker;

  void showImage(int aPlate, const QImage &aImage)
  {
    QListWidgetItem *tItem = mItems.value(aPlate);
    if (tItem)
    {
      tItem->setData(Picture,aImage);
      tItem->setData(Complete,true);
    }
  }
  void finishImages()
  {
    for (QListWidgetItem *tItem : mItems)
      tItem->setData(Complete,true);
  }

public:
  PlatePicker(QWidget *aParent, const Project &aProject)
      : QDialog(aParent), mWorker(aProject)
  {
    setWindowTitle("Choose a build plate");
    setStyleSheet("QDialog,QLabel,QListWidget {background:#121316;color:white;border:none;}"
                  "QPushButton {border:0;border-radius:6px;padding:8px 15px;"
                  "background:#36383c;color:white;font-weight:bold;}"
                  "QPushButton:default {background:#dc5700;} QPushButton:hover {background:#99440d;}");
    QVBoxLayout *tLayout = new QVBoxLayout(this);
    tLayout->setContentsMargins(16,16,16,16);
    tLayout->setSpacing(10);
    tLayout->addWidget(new QLabel("<span style='font-size:20px'><b>Choose a build plate</b></span>"));
    mList = new QListWidget;
    mList->setObjectName("plateGallery");
    mList->setAccessibleName("Build plates");
    mList->setViewMode(QListView::IconMode);
    mList->setMovement(QListView::Static);
    mList->setResizeMode(QListView::Adjust);
    mList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    mList->setSelectionMode(QAbstractItemView::SingleSelection);
    mList->setItemDelegate(new PlateTile(mList));
    mList->setMinimumSize(290,222);
    tLayout->addWidget(mList,1);
    for (int i : aProject.plates.keys())
    {
      QListWidgetItem *tItem = new QListWidgetItem(aProject.plates.value(i),mList);
      tItem->setToolTip(aProject.plates.value(i));
      tItem->setData(Number,i);
      tItem->setData(Count,aProject.plateCounts.value(i));
      tItem->setData(Name,aProject.plateNames.value(i));
      mItems.insert(i,tItem);
    }
    mList->setCurrentRow(0);
    QHBoxLayout *tActions = new QHBoxLayout;
    tLayout->addLayout(tActions);
    tActions->addWidget(new QLabel(QString("%1 occupied plates").arg(mItems.size())));
    tActions->addStretch();
    QPushButton *tCancel = new QPushButton("Cancel");
    QPushButton *tOpen = new QPushButton("Open plate");
    tOpen->setDefault(true);
    tActions->addWidget(tCancel);
    tActions->addWidget(tOpen);
    connect(tCancel,&QPushButton::clicked,this,&QDialog::reject);
    connect(tOpen,&QPushButton::clicked,this,&QDialog::accept);
    connect(mList,&QListWidget::itemDoubleClicked,this,&QDialog::accept);
    connect(&mWorker,&ThumbnailWorker::ready,this,&PlatePicker::showImage,Qt::QueuedConnection);
    connect(&mWorker,&QThread::finished,this,&PlatePicker::finishImages,Qt::QueuedConnection);
    resize(mItems.size()==2 ? 596 : 864,mItems.size()<=3 ? 364 : 588);
    mList->setFocus();
    mWorker.start();
  }

  int selectedPlate() const
  {
    return mList->currentItem() ? mList->currentItem()->data(Number).toInt() : 0;
  }
};
} // namespace

int choosePlate(QWidget *aParent, const Project &aProject)
{
  PlatePicker tPicker(aParent,aProject);
  return tPicker.exec() == QDialog::Accepted ? tPicker.selectedPlate() : 0;
}

#include "PlatePicker.moc"

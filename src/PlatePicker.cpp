// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file PlatePicker.cpp
 * @brief Select one build plate using preview thumbnails.
 * @date 2026-12-25
 *
 * @details Embedded images can be shown immediately. Background rendering fills missing previews
 *    without changing the selected plate.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------

#include "PlatePicker.hpp"
#include "Comparison.hpp"
#include "StudioImport.hpp"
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

namespace ColorMapper
{
namespace
{
enum Role
{
   Number = Qt::UserRole,
   Name,
   Count,
   Picture,
   Complete
};

//------------------------------------------------------------------------------
/**
 * @brief Limit both compressed-project expansion and decoded pixels.
 *
 * @details Never extract files to disk or ask a platform plugin to open an arbitrary URL. Prefer an
 *    embedded image to avoid decoding the plate geometry just for a gallery card.
 *
 * @param aZip Borrowed archive handle that remains open for this operation.
 * @param aName Lowercase archive member path.
 *
 * @return Decoded thumbnail, or a null image when unavailable.
 */
//------------------------------------------------------------------------------
QImage embedded(zip_t *aZip, const QString &aName)
{
   zip_stat_t tStat;
   if (zip_stat(aZip, aName.toUtf8().constData(), ZIP_FL_NOCASE, &tStat) != 0 || !tStat.size ||
       tStat.size > 8 * 1024 * 1024)
   {
      return QImage();
   }
   std::unique_ptr<zip_file_t, decltype(&zip_fclose)> tFile(zip_fopen_index(aZip, tStat.index, 0), zip_fclose);
   QByteArray tBytes(int(tStat.size), Qt::Uninitialized);
   char tEnd;
   if (!tFile || zip_fread(tFile.get(), tBytes.data(), tStat.size) != tBytes.size() ||
       zip_fread(tFile.get(), &tEnd, 1) != 0 || zip_fclose(tFile.release()) != 0)
   {
      return QImage();
   }
   QBuffer tBuffer(&tBytes);
   tBuffer.open(QIODevice::ReadOnly);
   const QByteArray tFormat = QImageReader::imageFormat(&tBuffer);
   if (tFormat != "png" && tFormat != "jpeg")
   {
      return QImage();
   }
   QImageReader tReader(&tBuffer, tFormat);
   const QSize tSize = tReader.size();
   if (tSize.isEmpty() || tSize.width() > 4096 || tSize.height() > 4096 ||
       qint64(tSize.width()) * tSize.height() > 8 * 1024 * 1024)
   {
      return QImage();
   }
   if (tSize.width() > 480 || tSize.height() > 300)
   {
      tReader.setScaledSize(tSize.scaled(480, 300, Qt::KeepAspectRatio));
   }
   return tReader.read();
}

//------------------------------------------------------------------------------
/**
 * @brief One worker keeps peak mesh memory independent of plate count.
 *
 * @details Deliver embedded images first and release each fallback mesh before loading another.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class ThumbnailWorker final : public QThread, private LoadProgress
{
   Q_OBJECT
   const QString mPath;
   const QMap<int, QStringList> mImages;

   //------------------------------------------------------------------------------
   /**
    * @brief Local cancellation marker used to unwind work at a progress checkpoint.
    *
    * @details The enclosing progress receiver throws this marker at a controlled checkpoint.
    *
    * @param None.
    *
    * @return Not applicable to a type declaration.
    */
   //------------------------------------------------------------------------------
   struct Stop
   {
   };

   //------------------------------------------------------------------------------
   /**
    * @brief Check cancellation while rendering missing thumbnails.
    *
    * @details An interruption request must stop a thumbnail load even when no visible progress bar is
    *    attached.
    *
    * @param 1 Progress percentage, ignored during thumbnail generation.
    * @param 2 Stage label, ignored during thumbnail generation.
    *
    * @return None.
    * @throws Stop If the dialog has requested interruption.
    */
   //------------------------------------------------------------------------------
   void report(int, const QString &) override
   {
      if (isInterruptionRequested())
      {
         throw Stop();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Load embedded images first and render geometry only for plates still missing a picture.
    *
    * @details The worker handles missing thumbnails without taking ownership of any gallery widgets.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void run() override
   {
      try
      {
         std::unique_ptr<zip_t, decltype(&zip_discard)> tZip(zip_open(mPath.toUtf8().constData(), ZIP_RDONLY, nullptr),
                                                             zip_discard);
         QList<int> tMissing;
         for (int tI : mImages.keys())
         {
            if (isInterruptionRequested())
            {
               return;
            }
            QImage tImage;
            if (tZip)
            {
               const QStringList tPaths = mImages.value(tI);
               for (const QString &tName : tPaths)
               {
                  tImage = embedded(tZip.get(), tName);
                  if (!tImage.isNull())
                  {
                     break;
                  }
               }
            }
            if (tImage.isNull())
            {
               tMissing.append(tI);
            }
            else
            {
               emit ready(tI, tImage);
            }
         }
         for (int tI : tMissing)
         {
            if (isInterruptionRequested())
            {
               return;
            }
            QImage tImage;
            try
            {
               Project tPlate;
               if (tZip && StudioImport::read(tZip.get(), tPlate, this, tI))
               {
                  tPlate.mScene.read(tPlate.mConvertedModel, tPlate.mConvertedParts, this);
                  tImage = Comparison::thumbnail(tPlate.mScene, tPlate.previewColors());
               }
            }
            catch (const std::exception &)
            {
               // A damaged plate must not prevent selection of another one.
            }
            emit ready(tI, tImage);
         }
      }
      catch (const Stop &)
      {
      }
      catch (const std::exception &)
      {
      } // The picker remains usable on resource failure.
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Copy the path and candidate image names before starting background work.
    *
    * @details Keep the input filename and plate inventory available for the duration of the thread.
    *
    * @param aProject Project containing the plate inventory.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   explicit ThumbnailWorker(const Project &aProject) : mPath(aProject.mPath), mImages(aProject.mPlateImages)
   {
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Stop thumbnail generation before destroying the thread.
    *
    * @details Stop thumbnail work before the dialog and its receiving widgets disappear.
    *
    * @param None.
    *
    * @return No value is returned by a destructor.
    */
   //------------------------------------------------------------------------------
   ~ThumbnailWorker() override
   {
      requestInterruption();
      wait();
   }
signals:
   //------------------------------------------------------------------------------
   /**
    * @brief Deliver a completed plate image to the GUI thread.
    *
    * @details The receiving slot uses the original plate ID rather than the row number.
    *
    * @param aPlate Actual plate ID from the archive, independent of its gallery position.
    * @param aImage Plate image produced by the thumbnail worker.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void ready(int aPlate, const QImage &aImage);
};

//------------------------------------------------------------------------------
/**
 * @brief Item delegate responsible for a thumbnail and its plate label.
 *
 * @details Embedded images can be shown immediately. Background rendering fills missing previews
 *    without changing the selected plate.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class PlateTile final : public QStyledItemDelegate
{
public:
   using QStyledItemDelegate::QStyledItemDelegate;

   //------------------------------------------------------------------------------
   /**
    * @brief Reserve a uniform card size for every plate.
    *
    * @details A consistent tile size keeps the gallery aligned while images arrive.
    *
    * @param 1 Item display options, unused for the fixed card size.
    * @param 2 Item index, unused for the fixed card size.
    *
    * @return Card size in logical pixels.
    */
   //------------------------------------------------------------------------------
   QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
   {
      return QSize(264, 220);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Draw the plate image, selection border and object count.
    *
    * @details Draw the background and label even when the preview is still pending.
    *
    * @param aP Painter supplied by the item view.
    * @param aOption Card bounds and selection state.
    * @param aIndex Plate row containing the thumbnail and count.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void paint(QPainter *aP, const QStyleOptionViewItem &aOption, const QModelIndex &aIndex) const override
   {
      aP->save();
      aP->setRenderHint(QPainter::Antialiasing);
      aP->setRenderHint(QPainter::SmoothPixmapTransform);
      const bool tSelected = aOption.state & QStyle::State_Selected;
      const QRect tCard = aOption.rect.adjusted(5, 5, -5, -5);
      const QRect tArt(tCard.x() + 7, tCard.y() + 6, tCard.width() - 14, 148);
      QLinearGradient tBackground(tCard.topLeft(), tCard.bottomLeft());
      tBackground.setColorAt(0, QColor("#16181c"));
      tBackground.setColorAt(.72, QColor("#303338"));
      tBackground.setColorAt(.74, QColor("#222428"));
      aP->setPen(QPen(tSelected ? QColor("#ff761c") : QColor("#45484d"), tSelected ? 2 : 1));
      aP->setBrush(tBackground);
      aP->drawRoundedRect(tCard, 10, 10);
      const QImage tImage = aIndex.data(Picture).value<QImage>();
      if (tImage.isNull())
      {
         aP->setPen(QColor("#b6bac2"));
         aP->drawText(tArt, Qt::AlignCenter,
                      aIndex.data(Complete).toBool() ? "Preview unavailable" : "Loading preview…");
      }
      else
      {
         QRect tFit(QPoint(), tImage.size().scaled(tArt.size(), Qt::KeepAspectRatio));
         tFit.moveCenter(tArt.center());
         aP->drawImage(tFit, tImage);
      }
      // Use a separate text treatment for the plate name and its object count.
      QFont tFont = aOption.font;
      tFont.setPixelSize(15);
      tFont.setBold(true);
      aP->setFont(tFont);
      aP->setPen(tSelected ? QColor("#ff883d") : QColor("#ffffff"));
      const int tCount = aIndex.data(Count).toInt();
      QRect tLine = tCard.adjusted(14, 158, -14, -30);
      aP->drawText(tLine, Qt::AlignVCenter | Qt::AlignLeft, QString("Plate %1").arg(aIndex.data(Number).toInt()));
      tFont.setPixelSize(13);
      tFont.setBold(false);
      aP->setFont(tFont);
      aP->setPen(QColor("#c4c7ce"));
      aP->drawText(tLine, Qt::AlignVCenter | Qt::AlignRight,
                   tCount == 1 ? QString("1 instance") : QString("%1 instances").arg(tCount));
      aP->drawText(tLine.translated(0, 21), Qt::AlignVCenter | Qt::AlignLeft,
                   aP->fontMetrics().elidedText(aIndex.data(Name).toString(), Qt::ElideRight, tLine.width()));
      aP->restore();
   }
};

//------------------------------------------------------------------------------
/**
 * @brief Select one build plate using preview thumbnails.
 *
 * @details Embedded images can be shown immediately. Background rendering fills missing previews
 *    without changing the selected plate.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class PlatePicker final : public QDialog
{
   QListWidget *mList;
   QMap<int, QListWidgetItem *> mItems;
   ThumbnailWorker mWorker;

   //------------------------------------------------------------------------------
   /**
    * @brief Update the card identified by its archive plate ID.
    *
    * @details Update the card associated with the delivered plate ID.
    *
    * @param aPlate Actual plate ID from the archive, independent of its gallery position.
    * @param aImage Plate image produced by the thumbnail worker.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void showImage(int aPlate, const QImage &aImage)
   {
      QListWidgetItem *tItem = mItems.value(aPlate);
      if (tItem)
      {
         tItem->setData(Picture, aImage);
         tItem->setData(Complete, true);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Complete the gallery update when thumbnail generation ends.
    *
    * @details Keep the gallery usable after the last thumbnail arrives.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void finishImages()
   {
      for (QListWidgetItem *tItem : mItems)
      {
         tItem->setData(Complete, true);
      }
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Present the occupied plates and start asynchronous thumbnail loading.
    *
    * @details A plate choice is independent of when its thumbnail finishes loading.
    *
    * @param aParent Owning widget.
    * @param aProject Plate inventory from the initial project scan.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   PlatePicker(QWidget *aParent, const Project &aProject) : QDialog(aParent), mWorker(aProject)
   {
      setWindowTitle("Choose a build plate");
      setStyleSheet("QDialog,QLabel,QListWidget {background:#121316;color:white;border:none;}"
                    "QPushButton {border:0;border-radius:6px;padding:8px 15px;"
                    "background:#36383c;color:white;font-weight:bold;}"
                    "QPushButton:default {background:#dc5700;} QPushButton:hover {background:#99440d;}");
      QVBoxLayout *tLayout = new QVBoxLayout(this);
      tLayout->setContentsMargins(16, 16, 16, 16);
      tLayout->setSpacing(10);
      tLayout->addWidget(new QLabel("<span style='font-size:20px'><b>Choose a build plate</b></span>"));
      // Build a selectable gallery before loading the thumbnail images.
      mList = new QListWidget;
      mList->setObjectName("plateGallery");
      mList->setAccessibleName("Build plates");
      mList->setViewMode(QListView::IconMode);
      mList->setMovement(QListView::Static);
      mList->setResizeMode(QListView::Adjust);
      mList->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
      mList->setSelectionMode(QAbstractItemView::SingleSelection);
      mList->setItemDelegate(new PlateTile(mList));
      mList->setMinimumSize(290, 222);
      tLayout->addWidget(mList, 1);
      for (int tI : aProject.mPlates.keys())
      {
         QListWidgetItem *tItem = new QListWidgetItem(aProject.mPlates.value(tI), mList);
         tItem->setToolTip(aProject.mPlates.value(tI));
         tItem->setData(Number, tI);
         tItem->setData(Count, aProject.mPlateCounts.value(tI));
         tItem->setData(Name, aProject.mPlateNames.value(tI));
         mItems.insert(tI, tItem);
      }
      // Provide a starting selection for keyboard navigation.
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
      connect(tCancel, &QPushButton::clicked, this, &QDialog::reject);
      connect(tOpen, &QPushButton::clicked, this, &QDialog::accept);
      connect(mList, &QListWidget::itemDoubleClicked, this, &QDialog::accept);
      connect(&mWorker, &ThumbnailWorker::ready, this, &PlatePicker::showImage, Qt::QueuedConnection);
      connect(&mWorker, &QThread::finished, this, &PlatePicker::finishImages, Qt::QueuedConnection);
      resize(mItems.size() == 2 ? 596 : 864, mItems.size() <= 3 ? 364 : 588);
      mList->setFocus();
      mWorker.start();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Resolve the selected row to the ID used in the archive.
    *
    * @details Resolve the selected gallery entry to the plate identifier stored by the slicer.
    *
    * @param None.
    *
    * @return Actual plate ID, or zero when no row is selected.
    */
   //------------------------------------------------------------------------------
   int selectedPlate() const
   {
      return mList->currentItem() ? mList->currentItem()->data(Number).toInt() : 0;
   }
};
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Show the occupied plates.
 *
 * @details Return the actual plate ID, or zero on cancel. Only an accepted dialog should trigger
 *    conversion of an individual plate.
 *
 * @param aParent Owning Qt widget.
 * @param aProject Project being processed.
 *
 * @return Selected plate ID, or zero on cancel.
 */
//------------------------------------------------------------------------------
int choosePlate(QWidget *aParent, const Project &aProject)
{
   PlatePicker tPicker(aParent, aProject);
   return tPicker.exec() == QDialog::Accepted ? tPicker.selectedPlate() : 0;
}
} // namespace ColorMapper

#include "PlatePicker.moc"

// UNCLASSIFIED

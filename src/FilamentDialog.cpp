// UNCLASSIFIED
// Copyright (c) 2026 Salt City Software
//------------------------------------------------------------------------------
/**
 * @file FilamentDialog.cpp
 * @brief Choose materials and manage the local catalog.
 * @date 2026-12-25
 *
 * @details Selections populate an editable spool record. Downloaded data must pass catalog checks
 *    before it replaces the installed copy.
 *
 * @param None. Inputs are documented on the individual functions.
 *
 * @return No file-level return value.
 */
//------------------------------------------------------------------------------
#include "MainWindow.hpp"
#include "Filament.hpp"
#include <QDesktopServices>
#include <QPlainTextEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QListWidget>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QTimer>

namespace ColorMapper
{
namespace
{
//------------------------------------------------------------------------------
/**
 * @brief Edit a copy of the rack.
 *
 * @details Catalog updates are independent of rack edits.
 *
 * @param None.
 *
 * @return Not applicable to a type declaration.
 */
//------------------------------------------------------------------------------
class FilamentDialog final : public QDialog
{
   PrinterProfile &mDraft;
   QListWidget *mTools = new QListWidget;
   QListWidget *mHits = new QListWidget;
   QComboBox *mSource = new QComboBox;
   QLineEdit *mSearch = new QLineEdit;
   QLabel *mStatus = new QLabel;
   QLabel *mOrigin = new QLabel;
   QPushButton *mUpdate = new QPushButton("Check for updates");
   QPushButton *mImport = new QPushButton("Import JSON…");
   QPushButton *mView = new QPushButton("Open JSON");
   QByteArray mSnapshot;
   QPushButton *mColor = new QPushButton;
   QDoubleSpinBox *mTd = new QDoubleSpinBox;
   QCheckBox *mEligible = new QCheckBox("Include in Auto-match");
   QMap<QString, QComboBox *> mFields;
   QJsonObject mDetails;
   Filament::Catalog mCatalog;
   QNetworkAccessManager mManager;
   QNetworkReply *mReply = nullptr;
   QByteArray mData;
   int mSlot = 0;

   //------------------------------------------------------------------------------
   /**
    * @brief Return the fixed upstream database identifier.
    *
    * @details The chosen snapshot determines the upstream record set used for manual updates.
    *
    * @param None.
    *
    * @return Identifier of the selected upstream catalog.
    */
   //------------------------------------------------------------------------------
   QString source() const
   {
      return mSource->currentData().toString();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Form the path under the current user's application data directory.
    *
    * @details Use a per-user location to avoid requiring write access to the installed application.
    *
    * @param None.
    *
    * @return Local filename for the selected source.
    */
   //------------------------------------------------------------------------------
   QString path() const
   {
      return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/filaments/" + source() +
             ".json";
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Open Prusa's page for the selected JSON snapshot.
    *
    * @details Opening the upstream page is a separate action from inspecting the local JSON.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void website()
   {
      QDesktopServices::openUrl(
          QUrl("https://github.com/prusa3d/prusa-fdm-mixer/blob/main/data/filament-library-" + source() + ".json"));
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Refresh the search index from local storage, even when offline.
    *
    * @details Keep browsing available without requiring a network connection.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void load()
   {
      mCatalog = Filament::Catalog();
      mView->setEnabled(false);
      mSnapshot.clear();
      mStatus->setText("Check for updates to download this catalog, or open a local JSON file.");
      if (QFile::exists(path()))
      {
         try
         {
            const QByteArray tData = Filament::Catalog::read(path());
            mCatalog = Filament::Catalog::parse(tData, source());
            mSnapshot = tData;
            mView->setEnabled(true);
            mStatus->setText(QString("%1 filaments  ·  %2 UTC")
                                 .arg(mCatalog.mRows.size())
                                 .arg(mCatalog.mDate.toUTC().toString("yyyy-MM-dd hh:mm")));
         }
         catch (const std::exception &aError)
         {
            mStatus->setText(QString::fromUtf8(aError.what()));
         }
      }
      search();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Limit widget creation while searching all catalog rows.
    *
    * @details Search the complete collection but populate only a bounded number of result widgets.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void search()
   {
      mHits->clear();
      const QStringList tWords = mSearch->text().simplified().split(' ');
      for (int tI = 0; tI < mCatalog.mRows.size() && mHits->count() < 200; ++tI)
      {
         const QJsonObject &tRow = mCatalog.mRows.at(tI);
         const QString tName = tRow.value("brand").toString() + " · " + tRow.value("material").toString() + " · " +
                               tRow.value("name").toString();
         const QString tHex = tRow.value("hex").toString();
         bool tFound = true;
         for (const QString &tWord : tWords)
         {
            if (!(tName + " " + tHex).contains(tWord, Qt::CaseInsensitive))
            {
               tFound = false;
               break;
            }
         }
         if (tFound)
         {
            QListWidgetItem *tItem = new QListWidgetItem(Studio::sphere(QColor(tHex)), tName, mHits);
            tItem->setData(Qt::UserRole, tI);
            tItem->setToolTip(tName.toHtmlEscaped() + " · " + tHex);
         }
      }
      mHits->setCurrentRow(0);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Validate before replacing the cached file.
    *
    * @details The same validation applies to imported files and network responses.
    *
    * @param aData Downloaded or imported catalog bytes.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void install(const QByteArray &aData)
   {
      if (!QDir().mkpath(QFileInfo(path()).absolutePath()))
      {
         throw std::runtime_error("Could not create the catalog directory.");
      }
      const bool tNew = Filament::Catalog::install(path(), source(), aData);
      load();
      mStatus->setText((tNew ? "Installed  ·  " : "Already current  ·  ") + mStatus->text());
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Inspect precisely the bytes used by the current local catalog.
    *
    * @details Read the installed snapshot so the displayed data matches the local database.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void viewJson()
   {
      QDialog tViewer(this);
      tViewer.setWindowTitle(mSource->currentText() + " — local JSON (read only)");
      tViewer.resize(840, 620);
      QVBoxLayout tLayout(&tViewer);
      QLabel tPath(path());
      tPath.setTextFormat(Qt::PlainText);
      tPath.setTextInteractionFlags(Qt::TextSelectableByMouse);
      tPath.setWordWrap(true);
      tLayout.addWidget(&tPath);
      QPlainTextEdit tText;
      tText.setReadOnly(true);
      tText.setLineWrapMode(QPlainTextEdit::NoWrap);
      tText.setStyleSheet("background:#17181b;color:white;");
      tText.setPlainText(QString::fromUtf8(mSnapshot));
      tLayout.addWidget(&tText);
      QDialogButtonBox tClose(QDialogButtonBox::Close);
      connect(&tClose, &QDialogButtonBox::rejected, &tViewer, &QDialog::reject);
      tLayout.addWidget(&tClose);
      tViewer.exec();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Allow manual installation when the network is unavailable.
    *
    * @details The selected file goes through the normal catalog validation path.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void importFile()
   {
      const QString tFile = QFileDialog::getOpenFileName(this, "Open " + mSource->currentText() + " catalog", QString(),
                                                         "Catalog (*.json)");
      if (tFile.isEmpty())
      {
         return;
      }
      try
      {
         install(Filament::Catalog::read(tFile));
      }
      catch (const std::exception &aError)
      {
         mStatus->setText(QString::fromUtf8(aError.what()));
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Collect a bounded response and abort oversized transfers.
    *
    * @details Apply the transfer limit while bytes arrive rather than after allocating the whole
    *    response.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void receive()
   {
      if (!mReply || !mReply->isOpen())
      {
         return;
      }
      mData += mReply->read(Filament::MaxBytes + 1 - mData.size());
      if (mData.size() > Filament::MaxBytes && !mReply->isFinished())
      {
         mReply->abort();
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Finish a manual update, retaining the old catalog on errors.
    *
    * @details Leave the existing catalog available if the request or the content check fails.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void finished()
   {
      receive();
      if (mReply->error() != QNetworkReply::NoError ||
          mReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
      {
         mStatus->setText("Download failed. " + mReply->errorString() + " Try Source website and Import JSON.");
      }
      else
      {
         try
         {
            install(mData);
         }
         catch (const std::exception &aError)
         {
            mStatus->setText(QString::fromUtf8(aError.what()));
         }
      }
      mData.clear();
      mReply->deleteLater();
      mReply = nullptr;
      mSource->setEnabled(true);
      mImport->setEnabled(true);
      mUpdate->setEnabled(true);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Download only the selected Prusa snapshot.
    *
    * @details Never send profile data. The request identifies the catalog and carries no spool
    *    configuration.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void download()
   {
      if (mReply)
      {
         return;
      }
      mSource->setEnabled(false);
      mImport->setEnabled(false);
      mUpdate->setEnabled(false);
      mStatus->setText("Checking for a newer catalog…");
      // Build the catalog request independently of the active printer profile.
      QNetworkRequest tRequest(
          QUrl("https://raw.githubusercontent.com/prusa3d/prusa-fdm-mixer/main/data/filament-library-" + source() +
               ".json"));
      tRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
      mReply = mManager.get(tRequest);
      mReply->setReadBufferSize(128 * 1024);
      connect(mReply, &QNetworkReply::readyRead, this, &FilamentDialog::receive);
      connect(mReply, &QNetworkReply::finished, this, &FilamentDialog::finished);
      QTimer::singleShot(45000, mReply, &QNetworkReply::abort);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Keep the tool list synchronized with the draft.
    *
    * @details Rebuild the label from the current draft so a tool change cannot leave stale material
    *    text.
    *
    * @param aSlot One-based printer slot.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void label(int aSlot)
   {
      const QJsonObject tInfo = mDraft.mFilaments.value(QString::number(aSlot)).toObject();
      const QColor tColor = mDraft.mColors.value(aSlot);
      QListWidgetItem *tRow = mTools->item(aSlot - 1);
      tRow->setIcon(Studio::sphere(tColor));
      QString tName = tInfo.value("name").toString();
      if (tName.isEmpty())
      {
         tName = Studio::colorName(tColor);
      }
      tRow->setText(QString("T%1   %2").arg(aSlot).arg(tName));
      tRow->setToolTip(tName.toHtmlEscaped() + " " + tColor.name());
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Record edits before moving to a different tool.
    *
    * @details Unspecified material measurements must remain distinguishable from real measurements.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void store()
   {
      if (!mSlot)
      {
         return;
      }
      for (const QString &tKey : mFields.keys())
      {
         const QString tText = mFields[tKey]->currentText().trimmed();
         if (tText.isEmpty())
         {
            mDetails.remove(tKey);
         }
         else
         {
            mDetails[tKey] = tText;
         }
      }
      // Leave an unspecified transmission distance out of the saved material record.
      if (mTd->value() > 0)
      {
         mDetails["td"] = mTd->value();
      }
      else
      {
         mDetails.remove("td");
      }
      if (mEligible->isChecked())
      {
         mDetails.remove("eligible");
      }
      else
      {
         mDetails["eligible"] = false;
      }
      // Use the physical slot number as the persistent key across tool changes.
      const QString tKey = QString::number(mSlot);
      if (mDetails.isEmpty())
      {
         mDraft.mFilaments.remove(tKey);
      }
      else
      {
         mDraft.mFilaments[tKey] = mDetails;
      }
      label(mSlot);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Display optional properties and the authoritative physical slot color.
    *
    * @details The physical palette is authoritative for the color used by the mapper.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void display()
   {
      for (const QString &tKey : mFields.keys())
      {
         mFields[tKey]->setEditText(mDetails.value(tKey).toString());
      }
      mTd->setValue(mDetails.value("td").toDouble());
      mEligible->setChecked(mDetails.value("eligible").toBool(true));
      mOrigin->setText(mDetails.contains("id")
                           ? "Based on " + mDetails.value("source").toString() + " / " + mDetails.value("id").toString()
                           : "Custom filament");
      const QColor tColor = mDraft.mColors.value(mSlot);
      mColor->setIcon(Studio::sphere(tColor));
      mColor->setText(tColor.name().toUpper() + "   Edit color…");
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Select a physical tool without committing the dialog.
    *
    * @details Store the current row before loading the next physical slot.
    *
    * @param aRow Zero-based model row.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void select(int aRow)
   {
      if (aRow < 0)
      {
         return;
      }
      store();
      // List rows start at zero. Profiles and slicer settings use one-based
      // tool numbers, including the string keys in the exported JSON.
      mSlot = aRow + 1;
      mDetails = mDraft.mFilaments.value(QString::number(mSlot)).toObject();
      display();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Use a copy of a record so subsequent downloads cannot change the rack.
    *
    * @details Copy the selected catalog data into this printer's editable profile.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void use()
   {
      if (!mHits->currentItem())
      {
         return;
      }
      const QJsonObject tRow = mCatalog.mRows.at(mHits->currentItem()->data(Qt::UserRole).toInt());
      mDetails = QJsonObject{
          {"source", source()},     {"brand", tRow.value("brand")},       {"name", tRow.value("name")},
          {"id", tRow.value("id")}, {"material", tRow.value("material")}, {"eligible", mEligible->isChecked()}};
      if (tRow.contains("td"))
      {
         mDetails["td"] = tRow.value("td");
      }
      const QString tName = tRow.value("name").toString();
      if (tRow.value("brand").toString() == "Prusament" && tRow.value("material").toString() == "PLA")
      {
         if (tName.contains("ColorMix", Qt::CaseInsensitive))
         {
            mDetails["product"] = "Prusament PLA ColorMix";
            mDetails["optics"] = "Semi-translucent";
         }
         else if (tName.contains("CMYK", Qt::CaseInsensitive))
         {
            mDetails["product"] = "Prusament PLA CMYK";
         }
      }
      mDraft.mColors[mSlot] = QColor(tRow.value("hex").toString());
      display();
      store();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Discard optional details while preserving the spool color.
    *
    * @details The user can remove material details without losing the selected RGB value.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void clear()
   {
      mDetails = QJsonObject();
      display();
      store();
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Edit the same physical color used by the mapping view.
    *
    * @details Update the draft swatch while the outer profile edit remains cancelable.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void color()
   {
      const QColor tNew = QColorDialog::getColor(mDraft.mColors.value(mSlot), this, "Loaded filament color",
                                                 QColorDialog::DontUseNativeDialog);
      if (tNew.isValid())
      {
         store();
         mDraft.mColors[mSlot] = tNew;
         display();
         label(mSlot);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Add a free-text property with optional suggested values.
    *
    * @details Suggested descriptions are conveniences, so custom material text remains possible.
    *
    * @param aForm Form receiving the new input.
    * @param aKey Filament record key.
    * @param aName Label displayed beside the field.
    * @param aOptions Allowed choices, empty for free text.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void field(QFormLayout *aForm, const QString &aKey, const QString &aName, const QStringList &aOptions = {})
   {
      QComboBox *tBox = new QComboBox;
      tBox->setObjectName(aKey);
      tBox->setEditable(true);
      tBox->setInsertPolicy(QComboBox::NoInsert);
      tBox->addItem("");
      tBox->addItems(aOptions);
      tBox->lineEdit()->setMaxLength(Filament::MaxText);
      tBox->lineEdit()->setPlaceholderText("Optional");
      tBox->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
      mFields.insert(aKey, tBox);
      aForm->addRow(aName, tBox);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Create the per-tool editor.
    *
    * @details The property controls edit one spool at a time.
    *
    * @param aColumns Layout receiving this section of the dialog.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void editor(QHBoxLayout *aColumns)
   {
      QFormLayout *tForm = new QFormLayout;
      tForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
      aColumns->addLayout(tForm, 4);
      tForm->addRow("Spool color", mColor);
      connect(mColor, &QPushButton::clicked, this, &FilamentDialog::color);
      field(tForm, "brand", "Manufacturer", {"Prusament"});
      field(tForm, "product", "Product", {"Prusament PLA ColorMix", "Prusament PLA CMYK"});
      field(tForm, "material", "Material", {"PLA", "PETG", "ABS", "ASA", "TPU", "PVA"});
      field(tForm, "name", "Color name");
      field(tForm, "optics", "Opacity", {"Opaque", "Semi-translucent", "Transparent"});
      field(tForm, "finish", "Finish", {"Standard", "Matte", "Silk", "Metallic", "Glossy"});
      mTd->setRange(0, 10000);
      mTd->setDecimals(4);
      mTd->setSingleStep(0.1);
      mTd->setSpecialValueText("Unknown");
      mTd->setSuffix(" mm");
      tForm->addRow("Transmission distance", mTd);
      tForm->addRow(mEligible);
      mOrigin->setTextFormat(Qt::PlainText);
      mOrigin->setWordWrap(true);
      tForm->addRow(mOrigin);
      QPushButton *tClear = new QPushButton("Clear details and keep color");
      tForm->addRow(tClear);
      connect(tClear, &QPushButton::clicked, this, &FilamentDialog::clear);
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Build the searchable offline catalog and its update controls.
    *
    * @details The catalog browser and property editor share the same staged selection.
    *
    * @param aColumns Layout receiving this section of the dialog.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void browser(QHBoxLayout *aColumns)
   {
      QVBoxLayout *tColumn = new QVBoxLayout;
      aColumns->addLayout(tColumn, 4);
      mSource->addItem("OpenPrintTag", "openprinttag");
      mSource->addItem("HueForge", "hueforge");
      tColumn->addWidget(mSource);
      QHBoxLayout *tActions = new QHBoxLayout;
      tColumn->addLayout(tActions);
      QPushButton *tWebsite = new QPushButton("Source website");
      tActions->addWidget(mUpdate);
      tActions->addWidget(tWebsite);
      QHBoxLayout *tFiles = new QHBoxLayout;
      tColumn->addLayout(tFiles);
      tFiles->addWidget(mView);
      tFiles->addWidget(mImport);
      mView->setObjectName("openCatalogJson");
      mView->setToolTip("View the installed catalog. Check for updates or import a file first.");
      connect(mView, &QPushButton::clicked, this, &FilamentDialog::viewJson);
      mStatus->setWordWrap(true);
      mStatus->setTextFormat(Qt::PlainText);
      tColumn->addWidget(mStatus);
      mSearch->setPlaceholderText("Search brand, material, name or hex");
      tColumn->addWidget(mSearch);
      tColumn->addWidget(mHits, 1);
      tColumn->addWidget(new QLabel("First 200 matches · Refine search for more"));
      QPushButton *tUse = new QPushButton("Use for selected tool");
      tUse->setObjectName("useFilament");
      tColumn->addWidget(tUse);
      connect(mSource, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &FilamentDialog::load);
      connect(tWebsite, &QPushButton::clicked, this, &FilamentDialog::website);
      connect(mUpdate, &QPushButton::clicked, this, &FilamentDialog::download);
      connect(mImport, &QPushButton::clicked, this, &FilamentDialog::importFile);
      connect(mSearch, &QLineEdit::textChanged, this, &FilamentDialog::search);
      connect(tUse, &QPushButton::clicked, this, &FilamentDialog::use);
      connect(mHits, &QListWidget::itemDoubleClicked, this, &FilamentDialog::use);
      load();
   }

public:
   //------------------------------------------------------------------------------
   /**
    * @brief Initialize an isolated draft for the active printer.
    *
    * @details Opening the dialog copies the active printer so cancellation requires no rollback.
    *
    * @param aParent Owning widget.
    * @param aDraft Editable printer snapshot for the duration of the dialog.
    *
    * @return No value is returned by a constructor.
    */
   //------------------------------------------------------------------------------
   FilamentDialog(QWidget *aParent, PrinterProfile &aDraft) : QDialog(aParent), mDraft(aDraft)
   {
      setWindowTitle("Loaded filaments — " + aDraft.mName);
      resize(1080, 570);
      setStyleSheet("QDialog,QLabel,QCheckBox {background:#17181b;color:#f6f6f6;} "
                    "QListWidget,QComboBox,QDoubleSpinBox,QLineEdit,QPushButton "
                    "{background:#292a2f;color:white;border:1px solid #515358;border-radius:5px;padding:5px;} "
                    "QListWidget::item{padding:5px;} QListWidget::item:selected,QPushButton:hover{background:#663618;} "
                    "QPushButton#useFilament,QPushButton#applyFilaments{background:#d75400;font-weight:bold;} "
                    "QComboBox QAbstractItemView{background:#292a2f;color:white;} QPushButton:disabled{color:#999;}");
      QVBoxLayout *tLayout = new QVBoxLayout(this);
      // Place the tool selection beside the material editor.
      QHBoxLayout *tColumns = new QHBoxLayout;
      tColumns->setSpacing(16);
      tLayout->addLayout(tColumns, 1);
      mTools->setObjectName("spools");
      mTools->setMinimumWidth(125);
      tColumns->addWidget(mTools, 2);
      editor(tColumns);
      browser(tColumns);
      for (int tId = 1; tId <= mDraft.mCount; ++tId)
      {
         mTools->addItem("");
         label(tId);
      }
      connect(mTools, &QListWidget::currentRowChanged, this, &FilamentDialog::select);
      mTools->setCurrentRow(0);
      QLabel *tHint =
          new QLabel("Experimental ColorMix uses opacity and transmission distance. Toggle it in Color mapping → •••.");
      tHint->setWordWrap(true);
      tLayout->addWidget(tHint);
      QDialogButtonBox *tButtons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Cancel);
      tLayout->addWidget(tButtons);
      QPushButton *tApply = tButtons->button(QDialogButtonBox::Apply);
      tApply->setObjectName("applyFilaments");
      connect(tApply, &QPushButton::clicked, this, &FilamentDialog::accept);
      connect(tButtons, &QDialogButtonBox::rejected, this, &FilamentDialog::reject);
      for (QPushButton *tButton : findChildren<QPushButton *>())
      {
         tButton->setAutoDefault(false);
      }
   }

   //------------------------------------------------------------------------------
   /**
    * @brief Save the last edited tool before returning the draft.
    *
    * @details Capture the visible row even when the user never switches to another spool.
    *
    * @param None.
    *
    * @return None.
    */
   //------------------------------------------------------------------------------
   void accept() override
   {
      store();
      if (!Filament::valid(mDraft.mFilaments))
      {
         QMessageBox::warning(this, "Filament details", "Remove control characters from the filament fields.");
         return;
      }
      QDialog::accept();
   }
};
} // namespace

//------------------------------------------------------------------------------
/**
 * @brief Edit filament information for the active printer and apply an accepted draft.
 *
 * @details Commit accepted material changes through the profile history mechanism.
 *
 * @param None.
 *
 * @return None.
 */
//------------------------------------------------------------------------------
void MainWindow::editFilaments()
{
   PrinterProfiles tProfiles = mComparison->profiles();
   FilamentDialog tDialog(this, tProfiles.mPrinters[tProfiles.mActive]);
   if (tDialog.exec() == QDialog::Accepted)
   {
      applyProfileChange(tProfiles);
   }
}
} // namespace ColorMapper
// UNCLASSIFIED

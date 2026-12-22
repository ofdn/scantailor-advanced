// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OcrModelDialog.h"

#include <QCompleter>
#include <QFileDialog>
#include <QInputDialog>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTimer>

namespace {
const char* const ASKED_KEY = "ocr/update_asked";
const int DAYS_BETWEEN_UPDATES = 30;

QString megabytes(qint64 bytes) {
  return QString::number(bytes / 1e6, 'f', bytes < 1e7 ? 1 : 0) + "\u00a0MB";
}
}  // namespace

OcrModelDialog::OcrModelDialog(QWidget* parent) : QDialog(parent) {
  ui.setupUi(this);
  setWindowModality(Qt::WindowModal);
  ui.languageBox->completer()->setFilterMode(Qt::MatchContains);
  ui.languageBox->completer()->setCompletionMode(QCompleter::PopupCompletion);
  QPushButton* okButton = ui.buttonBox->button(QDialogButtonBox::Ok);
  okButton->setMinimumWidth(okButton->fontMetrics().horizontalAdvance(tr("Download and use")) + 32);
  ui.alwaysCB->setChecked(OcrModels::isAlwaysUsed());

  connect(ui.languageBox, &QComboBox::currentIndexChanged, this, &OcrModelDialog::showModels);
  connect(ui.modelBox, &QComboBox::currentIndexChanged, this, &OcrModelDialog::showModel);
  connect(ui.fileButton, &QPushButton::clicked, this, &OcrModelDialog::addFromFile);
  connect(ui.linkButton, &QPushButton::clicked, this, &OcrModelDialog::addFromLink);
  connect(ui.updateButton, &QPushButton::clicked, this, &OcrModelDialog::updateList);
  connect(&m_models, &OcrModels::downloaded, this, &OcrModelDialog::modelReady);
  connect(&m_models, &OcrModels::failed, this, &OcrModelDialog::showFailure);
  connect(&m_models, &OcrModels::progress, this, [this](qint64 received, qint64 total) {
    ui.progressBar->setMaximum(total > 0 ? 100 : 0);
    ui.progressBar->setValue(total > 0 ? static_cast<int>(received * 100 / total) : 0);
  });
  connect(&m_models, &OcrModels::listUpdated, this, [this]() {
    const OcrModel current(model());
    setBusy(QString());
    showLanguages(m_models.find(current.id()));
    if (m_finishWhenReady) {
      accept();
    }
  });

  setBusy(QString());
  showLanguages(m_models.find(OcrModels::chosen().id()));
}

void OcrModelDialog::showEvent(QShowEvent* event) {
  QDialog::showEvent(event);
  if (!m_updateOffered) {
    m_updateOffered = true;
    QTimer::singleShot(0, this, &OcrModelDialog::offerUpdate);
  }
}

void OcrModelDialog::offerUpdate() {
  const QDate today(QDate::currentDate());
  const QDate asked(QSettings().value(ASKED_KEY).toDate());
  if ((m_models.updated().daysTo(today) < DAYS_BETWEEN_UPDATES)
      || (asked.isValid() && (asked.daysTo(today) < DAYS_BETWEEN_UPDATES))) {
    return;
  }
  QSettings().setValue(ASKED_KEY, today);
  if (QMessageBox::question(this, windowTitle(),
                            tr("The list of models is from %1. Get the latest list from GitHub?")
                                .arg(QLocale().toString(m_models.updated(), "dd MMMM yyyy")))
      == QMessageBox::Yes) {
    updateList();
  }
}

void OcrModelDialog::showLanguages(const OcrModel& selected) {
  {
    const QSignalBlocker blocker(ui.languageBox);
    ui.languageBox->clear();
    for (const auto& language : m_models.languages()) {
      ui.languageBox->addItem(language.second, language.first);
    }
    const int index = ui.languageBox->findData(selected.isNull() ? "ori" : selected.language());
    ui.languageBox->setCurrentIndex(qMax(0, index));
  }
  showModels();
  const int index = ui.modelBox->findData(selected.id());
  if (index >= 0) {
    ui.modelBox->setCurrentIndex(index);
  }
  ui.listLabel->setText(
      tr("List of models: %1").arg(QLocale().toString(m_models.updated(), "dd MMMM yyyy")));
}

void OcrModelDialog::showModels() {
  {
    const QSignalBlocker blocker(ui.modelBox);
    ui.modelBox->clear();
    int installed = -1;
    for (const OcrModel& model : m_models.modelsFor(ui.languageBox->currentData().toString())) {
      if ((installed < 0) && model.isInstalled()) {
        installed = ui.modelBox->count();
      }
      ui.modelBox->addItem(model.title(), model.id());
    }
    ui.modelBox->setCurrentIndex(qMax(0, installed));
  }
  showModel();
}

void OcrModelDialog::showModel() {
  const OcrModel current(model());
  QString state;
  bool outdated = false;
  if (current.isInstalled()) {
    outdated = !current.isCurrent();
    state = outdated ? tr("On this computer. A newer version is available (%1).").arg(megabytes(current.size))
                     : tr("On this computer, ready to use.");
  } else {
    state = tr("Not on this computer yet. It is downloaded once (%1).").arg(megabytes(current.size));
  }
  const QString source(current.size > 0 ? tr("File: %1 from %2").arg(current.path, current.repo)
                                        : tr("File: %1").arg(current.path));
  ui.modelLabel->setText(current.description() + "\n" + source + "\n" + state);
  ui.buttonBox->button(QDialogButtonBox::Ok)
      ->setText(!current.isInstalled() ? tr("Download and use") : outdated ? tr("Update and use") : tr("Use this model"));
}

OcrModel OcrModelDialog::model() const {
  return m_models.find(ui.modelBox->currentData().toString());
}

void OcrModelDialog::setBusy(const QString& text) {
  const bool busy = !text.isEmpty();
  for (QWidget* widget : std::initializer_list<QWidget*>{ui.languageBox, ui.modelBox, ui.fileButton, ui.linkButton,
                                                         ui.updateButton, ui.alwaysCB,
                                                         ui.buttonBox->button(QDialogButtonBox::Ok)}) {
    widget->setEnabled(!busy);
  }
  ui.progressLabel->setText(text);
  ui.progressLabel->setVisible(busy);
  ui.progressBar->setRange(0, 0);
  ui.progressBar->setVisible(busy);
}

void OcrModelDialog::accept() {
  const OcrModel current(model());
  if (current.isNull() || m_models.isBusy()) {
    return;
  }
  if (current.isInstalled() && current.isCurrent()) {
    finish(current);
    return;
  }
  const bool listChecked = m_finishWhenReady || (m_models.updated() == QDate::currentDate());
  m_finishWhenReady = true;
  if (!listChecked) {
    // the list first, so the newest version is fetched
    updateList();
    return;
  }
  setBusy(tr("Downloading %1 (%2)").arg(current.name(), megabytes(current.size)));
  m_models.download(current);
}

void OcrModelDialog::finish(const OcrModel& model) {
  OcrModels::setChosen(model, ui.alwaysCB->isChecked());
  QDialog::accept();
}

void OcrModelDialog::reject() {
  if (m_models.isBusy()) {
    m_finishWhenReady = false;
    m_models.cancel();
    setBusy(QString());
    return;
  }
  QDialog::reject();
}

void OcrModelDialog::addFromFile() {
  const QString path(QFileDialog::getOpenFileName(this, tr("Open a model"), QString(),
                                                  tr("Tesseract models") + " (*.traineddata)"));
  if (path.isEmpty()) {
    return;
  }
  QString error;
  const OcrModel added(m_models.addFile(path, &error));
  if (added.isNull()) {
    showFailure(error);
  } else {
    modelReady(added);
  }
}

void OcrModelDialog::addFromLink() {
  const QString link(QInputDialog::getText(this, tr("Add a model from a link"),
                                           tr("Link to a .traineddata file, such as a GitHub page:")));
  if (!link.isEmpty()) {
    setBusy(tr("Downloading"));
    m_models.downloadLink(link);
  }
}

void OcrModelDialog::updateList() {
  setBusy(tr("Getting the latest list of models"));
  m_models.updateList();
}

void OcrModelDialog::modelReady(const OcrModel& model) {
  setBusy(QString());
  if (m_finishWhenReady) {
    finish(model);
  } else {
    showLanguages(model);
  }
}

void OcrModelDialog::showFailure(const QString& reason) {
  m_finishWhenReady = false;
  setBusy(QString());
  QMessageBox::warning(this, windowTitle(), reason);
}

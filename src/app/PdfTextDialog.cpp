// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PdfTextDialog.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QThread>
#include <algorithm>

#include "OcrModelDialog.h"

namespace {
const char* const SOURCE_KEY = "ocr/pdf_folder";
const char* const TARGET_KEY = "ocr/pdf_target_folder";
const char* const REPORT = "ocr-report.csv";

QString quoted(QString text) {
  return '"' + text.replace('"', "\"\"") + '"';
}
}  // namespace

PdfTextDialog::PdfTextDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("Add text to PDFs"));
  setMinimumWidth(560);

  m_sourceEdit = new QLineEdit(QSettings().value(SOURCE_KEY).toString());
  m_targetEdit = new QLineEdit(QSettings().value(TARGET_KEY).toString());
  m_modelLabel = new QLabel;
  m_statusLabel = new QLabel(tr("Books already in the second folder are left out, so you can stop and start again."));
  m_statusLabel->setWordWrap(true);
  m_statusLabel->setTextFormat(Qt::PlainText);
  m_progressBar = new QProgressBar;
  m_progressBar->setValue(0);
  m_startButton = new QPushButton(tr("Start"));
  m_startButton->setDefault(true);
  m_closeButton = new QPushButton(tr("Close"));

  auto* grid = new QGridLayout(this);
  const auto addRow = [this, grid](int row, const QString& text, QWidget* field, const QString& button,
                                   const QString& name, void (PdfTextDialog::*slot)()) {
    auto* label = new QLabel(text);
    label->setBuddy(field);
    auto* chooseButton = new QPushButton(button);
    chooseButton->setAccessibleName(name);
    chooseButton->setAutoDefault(false);
    connect(chooseButton, &QPushButton::clicked, this, slot);
    m_chooseButtons << chooseButton;
    grid->addWidget(label, row, 0);
    grid->addWidget(field, row, 1);
    grid->addWidget(chooseButton, row, 2);
  };
  addRow(0, tr("Folder with PDFs"), m_sourceEdit, tr("Choose ..."), tr("Choose the folder with PDFs"),
         &PdfTextDialog::chooseSource);
  addRow(1, tr("Save in"), m_targetEdit, tr("Choose ..."), tr("Choose the folder to save in"),
         &PdfTextDialog::chooseTarget);
  addRow(2, tr("Model"), m_modelLabel, tr("Change ..."), tr("Change the model"), &PdfTextDialog::chooseModel);
  grid->addWidget(m_progressBar, 3, 0, 1, 3);
  grid->addWidget(m_statusLabel, 4, 0, 1, 3);
  auto* buttons = new QHBoxLayout;
  buttons->addStretch();
  buttons->addWidget(m_startButton);
  buttons->addWidget(m_closeButton);
  grid->setRowStretch(4, 1);
  grid->addLayout(buttons, 5, 0, 1, 3);
  grid->setColumnStretch(1, 1);

  connect(m_startButton, &QPushButton::clicked, this, &PdfTextDialog::start);
  connect(m_closeButton, &QPushButton::clicked, this, &PdfTextDialog::reject);
  showModel();
}

void PdfTextDialog::showModel() {
  const OcrModel model(OcrModels::chosen());
  m_modelLabel->setText(OcrModels::languageName(model.language()) + ", " + model.name());
}

void PdfTextDialog::chooseSource() {
  const QString folder(QFileDialog::getExistingDirectory(this, tr("Folder with PDFs"), m_sourceEdit->text()));
  if (!folder.isEmpty()) {
    m_sourceEdit->setText(QDir::toNativeSeparators(folder));
    m_targetEdit->setText(QDir::toNativeSeparators(folder + " with text"));
  }
}

void PdfTextDialog::chooseTarget() {
  const QString folder(QFileDialog::getExistingDirectory(this, tr("Save in"), m_targetEdit->text()));
  if (!folder.isEmpty()) {
    m_targetEdit->setText(QDir::toNativeSeparators(folder));
  }
}

void PdfTextDialog::chooseModel() {
  OcrModelDialog(this).exec();
  showModel();
}

QString PdfTextDialog::targetFor(const QString& book) const {
  return QDir(m_target).filePath(QDir(m_source).relativeFilePath(book));
}

QStringList PdfTextDialog::findBooks() const {
  QStringList books;
  QDirIterator it(m_source, {"*.pdf"}, QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    const QString book(it.next());
    // macOS leaves small files named ._book.pdf on shared disks
    if (!it.fileName().startsWith("._") && !book.startsWith(m_target + '/')) {
      books << book;
    }
  }
  books.sort();
  return books;
}

void PdfTextDialog::start() {
  const QString source(QDir::fromNativeSeparators(m_sourceEdit->text().trimmed()));
  const QString target(QDir::fromNativeSeparators(m_targetEdit->text().trimmed()));
  if (source.isEmpty() || !QDir(source).exists()) {
    QMessageBox::warning(this, windowTitle(), tr("Choose the folder with your PDFs."));
    return;
  }
  if (target.isEmpty() || !QDir().mkpath(target)) {
    QMessageBox::warning(this, windowTitle(), tr("Choose a folder to save in."));
    return;
  }
  m_source = QDir(source).canonicalPath();
  m_target = QDir(target).canonicalPath();
  if (m_source == m_target) {
    QMessageBox::warning(this, windowTitle(), tr("Choose another folder to save in, so your PDFs stay as they are."));
    return;
  }
  if (!OcrModels::chosen().isInstalled()) {
    chooseModel();
    if (!OcrModels::chosen().isInstalled()) {
      return;
    }
  }

  const QStringList books(findBooks());
  if (books.isEmpty()) {
    QMessageBox::information(this, windowTitle(), tr("There are no PDFs in this folder."));
    return;
  }
  QSettings().setValue(SOURCE_KEY, m_sourceEdit->text());
  QSettings().setValue(TARGET_KEY, m_targetEdit->text());

  m_done = m_already = m_hadText = m_failed = 0;
  m_waiting.clear();
  for (const QString& book : books) {
    if (QFile::exists(targetFor(book))) {
      ++m_already;
    } else {
      m_waiting << book;
    }
  }
  m_progressBar->setMaximum(m_waiting.size());
  m_progressBar->setValue(0);
  setRunning(true);
  startNext();
}

void PdfTextDialog::startNext() {
  // the other half is left for whoever is using the computer
  const int atOnce = std::max(1, QThread::idealThreadCount() / 2);
  while (!m_waiting.isEmpty() && (m_jobs.size() < atOnce)) {
    const QString book(m_waiting.takeFirst());
    auto* job = new PdfTextJob(book, targetFor(book), OcrModels::chosen(), this);
    connect(job, &PdfTextJob::progress, this, &PdfTextDialog::showProgress);
    // queued, as a job can fail while it is being started
    connect(
        job, &PdfTextJob::finished, this,
        [this, job](PdfTextJob::Result result, const QString& reason) { jobFinished(job, result, reason); },
        Qt::QueuedConnection);
    m_jobs << job;
    job->start();
  }
  if (m_jobs.isEmpty()) {
    setRunning(false);
    m_statusLabel->setText(summary());
  } else {
    showProgress();
  }
}

void PdfTextDialog::jobFinished(PdfTextJob* job, PdfTextJob::Result result, const QString& reason) {
  if (!m_jobs.removeOne(job)) {
    return;
  }
  switch (result) {
    case PdfTextJob::DONE:
      ++m_done;
      writeReport(job->source(), tr("text added"));
      break;
    case PdfTextJob::HAS_TEXT:
      ++m_hadText;
      writeReport(job->source(), tr("left out, has text already"));
      break;
    case PdfTextJob::FAILED:
      ++m_failed;
      writeReport(job->source(), tr("failed: %1").arg(reason));
      break;
  }
  job->deleteLater();
  m_progressBar->setValue(m_done + m_hadText + m_failed);
  startNext();
}

void PdfTextDialog::writeReport(const QString& book, const QString& result) {
  QFile report(QDir(m_target).filePath(REPORT));
  const bool isNew = !report.exists();
  if (!report.open(QIODevice::Append)) {
    return;
  }
  if (isNew) {
    // Excel needs the mark to read Odia names
    report.write("\xEF\xBB\xBF" + (tr("File") + ',' + tr("Result")).toUtf8() + "\r\n");
  }
  report.write((quoted(QDir(m_source).relativeFilePath(book)) + ',' + quoted(result)).toUtf8() + "\r\n");
}

void PdfTextDialog::showProgress() {
  QStringList lines;
  for (const PdfTextJob* job : m_jobs) {
    lines << job->status();
  }
  m_statusLabel->setText(lines.join('\n'));
}

void PdfTextDialog::stop() {
  m_waiting.clear();
  qDeleteAll(m_jobs);
  m_jobs.clear();
  setRunning(false);
  m_statusLabel->setText(tr("Stopped.") + ' ' + summary());
}

QString PdfTextDialog::summary() const {
  return tr("Text added: %1. Done before: %2. Had text already: %3. Failed: %4.")
             .arg(m_done)
             .arg(m_already)
             .arg(m_hadText)
             .arg(m_failed)
         + '\n' + tr("The list is in %1.").arg(QDir::toNativeSeparators(QDir(m_target).filePath(REPORT)));
}

void PdfTextDialog::setRunning(bool running) {
  m_sourceEdit->setEnabled(!running);
  m_targetEdit->setEnabled(!running);
  for (QPushButton* button : m_chooseButtons) {
    button->setEnabled(!running);
  }
  m_startButton->setEnabled(!running);
  m_closeButton->setText(running ? tr("Stop") : tr("Close"));
}

void PdfTextDialog::reject() {
  if (m_jobs.isEmpty()) {
    QDialog::reject();
  } else {
    stop();
  }
}

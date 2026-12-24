// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OcrDialog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QRegularExpression>

QString ocrProgram(const QString& name) {
#ifdef Q_OS_WIN
  return QCoreApplication::applicationDirPath() + "/ocr/" + name + ".exe";
#else
  return QCoreApplication::applicationDirPath() + "/" + name;
#endif
}

OcrDialog::OcrDialog(const QStringList& images, const QString& pdfPath, const OcrModel& model, QWidget* parent)
    : QProgressDialog(QString(), tr("Cancel"), 0, images.size(), parent), m_images(images), m_model(model) {
  const QFileInfo pdf(pdfPath);
  m_basePath = pdf.dir().filePath(pdf.completeBaseName());

  setLabelText(pageText(0));
  setWindowTitle(tr("Recognize text"));
  setWindowModality(Qt::WindowModal);
  setMinimumDuration(0);
  setAutoClose(false);
  setAutoReset(false);

  connect(&m_process, &QProcess::readyReadStandardError, this, &OcrDialog::readProgress);
  connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, &OcrDialog::processFinished);
  connect(&m_process, &QProcess::errorOccurred, this, &OcrDialog::processFailed);
  connect(this, &QProgressDialog::canceled, this, &QObject::deleteLater);
}

OcrDialog::~OcrDialog() {
  m_process.disconnect(this);
  if (m_process.state() != QProcess::NotRunning) {
    m_process.kill();
    m_process.waitForFinished();
  }
}

void OcrDialog::start() {
  QFile list(m_tempDir.filePath("pages.txt"));
  if (!list.open(QIODevice::WriteOnly)) {
    fail(list.errorString());
    return;
  }
  for (const QString& image : m_images) {
    list.write(QDir::toNativeSeparators(image).toUtf8() + '\n');
  }
  list.close();

  // written to the temporary folder first, so a stopped run leaves no half PDF behind
  m_process.start(ocrProgram("tesseract"),
                  {QDir::toNativeSeparators(list.fileName()), QDir::toNativeSeparators(m_tempDir.filePath("book")),
                   "--tessdata-dir", QDir::toNativeSeparators(m_model.folder()), "-l", m_model.name(), "--psm", "3",
                   "-c", "tessedit_create_pdf=1", "-c", "tessedit_create_txt=1"});
  show();
}

QString OcrDialog::modelText() const {
  return tr("Language: %1").arg(OcrModels::languageName(m_model.language())) + "\n"
         + tr("Model: %1 (%2)").arg(m_model.name(), m_model.source());
}

QString OcrDialog::pageText(int page) const {
  return tr("Reading page %1 of %2").arg(page + 1).arg(m_images.size()) + "\n\n" + modelText();
}

void OcrDialog::readProgress() {
  m_log += QString::fromUtf8(m_process.readAllStandardError());
  static const QRegularExpression pageLine("^Page (\\d+) : ", QRegularExpression::MultilineOption);
  int page = 0;
  for (auto it = pageLine.globalMatch(m_log); it.hasNext();) {
    page = it.next().captured(1).toInt();
  }
  if (page < m_images.size()) {
    setValue(page);
    setLabelText(pageText(page));
  }
}

void OcrDialog::processFinished(int exitCode, QProcess::ExitStatus status) {
  readProgress();
  if ((status != QProcess::NormalExit) || (exitCode != 0)) {
    fail(tr("Stopped at page %1: %2").arg(value() + 1).arg(QFileInfo(m_images.value(value())).fileName()) + "\n\n"
         + m_log.right(500));
    return;
  }

  for (const char* extension : {".pdf", ".txt"}) {
    const QString target(m_basePath + extension);
    QFile::remove(target);
    if (!QFile::copy(m_tempDir.filePath(QString("book") + extension), target)) {
      fail(tr("Could not write %1").arg(QDir::toNativeSeparators(target)));
      return;
    }
  }
  hide();
  QMessageBox::information(parentWidget(), tr("Recognize text"),
                           tr("Saved:") + "\n" + QDir::toNativeSeparators(m_basePath + ".pdf") + "\n"
                               + QDir::toNativeSeparators(m_basePath + ".txt") + "\n\n" + modelText());
  deleteLater();
}

void OcrDialog::processFailed(QProcess::ProcessError error) {
  if (error == QProcess::FailedToStart) {
    fail(tr("Could not start %1").arg(QDir::toNativeSeparators(ocrProgram("tesseract"))));
  }
}

void OcrDialog::fail(const QString& reason) {
  hide();
  QMessageBox::warning(parentWidget(), tr("Recognize text"), reason);
  deleteLater();
}

// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "PdfTextJob.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <algorithm>

#include "OcrDialog.h"

namespace {
// a scanner's stamp or a page number alone is less than this
const int LETTERS_ON_A_PAGE = 100;

// qpdf returns 3 when it repaired something
const int QPDF_WARNINGS = 3;
}  // namespace

PdfTextJob::PdfTextJob(const QString& source, const QString& target, const OcrModel& model, QObject* parent)
    : QObject(parent), m_source(source), m_target(target), m_model(model) {
  QProcessEnvironment environment(QProcessEnvironment::systemEnvironment());
  environment.insert("OMP_THREAD_LIMIT", "1");
  m_process.setProcessEnvironment(environment);
  m_process.setProcessChannelMode(QProcess::MergedChannels);
  connect(&m_process, &QProcess::readyRead, this, &PdfTextJob::readOutput);
  connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, &PdfTextJob::stepFinished);
  connect(&m_process, &QProcess::errorOccurred, this, &PdfTextJob::stepFailed);
}

PdfTextJob::~PdfTextJob() {
  m_process.disconnect(this);
  if (m_process.state() != QProcess::NotRunning) {
    m_process.kill();
    m_process.waitForFinished();
  }
}

QString PdfTextJob::temp(const QString& name) const {
  return QDir::toNativeSeparators(m_tempDir.filePath(name));
}

QString PdfTextJob::status() const {
  const QString name(QFileInfo(m_source).fileName());
  return (m_page > 0) ? tr("%1, page %2 of %3").arg(name).arg(m_page).arg(m_pageCount) : name;
}

void PdfTextJob::start() {
  run(CHECK_TEXT);
}

void PdfTextJob::run(Step step) {
  m_step = step;
  m_log.clear();
  const QString source(QDir::toNativeSeparators(m_source));
  switch (step) {
    case CHECK_TEXT:
      m_process.start(ocrProgram("mutool"), {"draw", "-q", "-F", "txt", "-o", temp("old.txt"), source});
      break;
    case DRAW_PAGES:
      // width and height keep pages with a wrong size from growing huge
      m_process.start(ocrProgram("mutool"), {"draw", "-q", "-r", "300", "-w", "3500", "-h", "5000", "-c", "gray", "-o",
                                             temp("page%06d.png"), source});
      break;
    case READ_PAGES:
      m_process.start(ocrProgram("tesseract"),
                      {temp("pages.txt"), temp("text"), "--tessdata-dir", QDir::toNativeSeparators(m_model.folder()),
                       "-l", m_model.name(), "--psm", "3", "-c", "tessedit_create_pdf=1", "-c", "tessedit_create_txt=1",
                       "-c", "textonly_pdf=1"});
      break;
    case ADD_TEXT:
      m_process.start(ocrProgram("qpdf"), {source, "--overlay", temp("text.pdf"), "--", temp("book.pdf")});
      break;
  }
}

void PdfTextJob::readOutput() {
  m_log += QString::fromUtf8(m_process.readAll());
  if (m_step != READ_PAGES) {
    return;
  }
  static const QRegularExpression pageLine("^Page (\\d+) : ", QRegularExpression::MultilineOption);
  int page = 0;
  for (auto it = pageLine.globalMatch(m_log); it.hasNext();) {
    page = it.next().captured(1).toInt() + 1;
  }
  if (page > m_page) {
    m_page = std::min(page, m_pageCount);
    emit progress();
  }
}

void PdfTextJob::stepFinished(int exitCode, QProcess::ExitStatus status) {
  readOutput();
  const bool repaired = (m_step == ADD_TEXT) && (exitCode == QPDF_WARNINGS);
  if ((status != QProcess::NormalExit) || ((exitCode != 0) && !repaired)) {
    finish(FAILED, m_log.trimmed().right(300).simplified());
    return;
  }
  next();
}

void PdfTextJob::next() {
  switch (m_step) {
    case CHECK_TEXT:
      if (hasText()) {
        finish(HAS_TEXT);
      } else {
        run(DRAW_PAGES);
      }
      break;
    case DRAW_PAGES:
      if (listPages()) {
        m_page = 1;
        emit progress();
        run(READ_PAGES);
      } else {
        finish(FAILED, tr("Could not read the pages"));
      }
      break;
    case READ_PAGES:
      run(ADD_TEXT);
      break;
    case ADD_TEXT: {
      const QFileInfo target(m_target);
      const QDir folder(target.dir());
      // the PDF comes last, because a finished book is known by its PDF
      if (save("text.txt", folder.filePath(target.completeBaseName() + ".txt")) && save("book.pdf", m_target)) {
        finish(DONE);
      } else {
        finish(FAILED, tr("Could not write %1").arg(QDir::toNativeSeparators(m_target)));
      }
      break;
    }
  }
}

void PdfTextJob::stepFailed(QProcess::ProcessError error) {
  if (error == QProcess::FailedToStart) {
    finish(FAILED, tr("Could not start %1").arg(QDir::toNativeSeparators(m_process.program())));
  }
}

bool PdfTextJob::hasText() const {
  QFile file(m_tempDir.filePath("old.txt"));
  if (!file.open(QIODevice::ReadOnly)) {
    return false;
  }
  const QString text(QString::fromUtf8(file.readAll()));
  const auto letters = std::count_if(text.begin(), text.end(), [](QChar c) { return c.isLetterOrNumber(); });
  return letters > LETTERS_ON_A_PAGE * std::max<qint64>(1, text.count('\f'));
}

bool PdfTextJob::listPages() {
  const QDir folder(m_tempDir.path());
  const QStringList pages(folder.entryList({"page*.png"}, QDir::Files, QDir::Name));
  QFile list(folder.filePath("pages.txt"));
  if (pages.isEmpty() || !list.open(QIODevice::WriteOnly)) {
    return false;
  }
  for (const QString& page : pages) {
    list.write(temp(page).toUtf8() + '\n');
  }
  m_pageCount = pages.size();
  return true;
}

bool PdfTextJob::save(const QString& file, const QString& path) {
  const QString part(path + ".part");
  QDir().mkpath(QFileInfo(path).path());
  QFile::remove(part);
  if (!QFile::copy(m_tempDir.filePath(file), part)) {
    QFile::remove(part);
    return false;
  }
  QFile::remove(path);
  return QFile::rename(part, path);
}

void PdfTextJob::finish(Result result, const QString& reason) {
  emit finished(result, reason);
}

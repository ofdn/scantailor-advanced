// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_APP_PDFTEXTJOB_H_
#define SCANTAILOR_APP_PDFTEXTJOB_H_

#include <QObject>
#include <QProcess>
#include <QTemporaryDir>

#include "OcrModels.h"

/**
 * Reads one scanned PDF with Tesseract and saves a copy with the text behind
 * the pages, and a text file. The pages themselves stay as they are.
 */
class PdfTextJob : public QObject {
  Q_OBJECT
 public:
  enum Result { DONE, HAS_TEXT, FAILED };

  PdfTextJob(const QString& source, const QString& target, const OcrModel& model, QObject* parent = nullptr);

  ~PdfTextJob() override;

  void start();

  QString source() const { return m_source; }

  /** Such as "book.pdf, page 3 of 120". */
  QString status() const;

 signals:
  void progress();

  void finished(PdfTextJob::Result result, const QString& reason);

 private slots:
  void readOutput();

  void stepFinished(int exitCode, QProcess::ExitStatus status);

  void stepFailed(QProcess::ProcessError error);

 private:
  enum Step { CHECK_TEXT, DRAW_PAGES, READ_PAGES, ADD_TEXT };

  void run(Step step);

  void next();

  bool hasText() const;

  bool listPages();

  bool save(const QString& file, const QString& path);

  void finish(Result result, const QString& reason = QString());

  QString temp(const QString& name) const;

  QString m_source;
  QString m_target;
  OcrModel m_model;
  QTemporaryDir m_tempDir;
  QProcess m_process;
  QString m_log;
  Step m_step = CHECK_TEXT;
  int m_page = 0;
  int m_pageCount = 0;
};

#endif  // ifndef SCANTAILOR_APP_PDFTEXTJOB_H_

// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_APP_OCRDIALOG_H_
#define SCANTAILOR_APP_OCRDIALOG_H_

#include <QProcess>
#include <QProgressDialog>
#include <QStringList>
#include <QTemporaryDir>

#include "OcrModels.h"

/** The path of a program that comes with the app: tesseract, mutool or qpdf. */
QString ocrProgram(const QString& name);

/**
 * Runs the bundled Tesseract over the output pages and writes a searchable PDF
 * and a text file next to it.
 */
class OcrDialog : public QProgressDialog {
  Q_OBJECT
 public:
  OcrDialog(const QStringList& images, const QString& pdfPath, const OcrModel& model, QWidget* parent = nullptr);

  ~OcrDialog() override;

  void start();

 private slots:
  void readProgress();

  void processFinished(int exitCode, QProcess::ExitStatus status);

  void processFailed(QProcess::ProcessError error);

 private:
  void fail(const QString& reason);

  QString pageText(int page) const;

  QString modelText() const;

  QStringList m_images;
  OcrModel m_model;
  QString m_basePath;
  QTemporaryDir m_tempDir;
  QProcess m_process;
  QString m_log;
};

#endif  // ifndef SCANTAILOR_APP_OCRDIALOG_H_

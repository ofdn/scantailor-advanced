// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_APP_PDFTEXTDIALOG_H_
#define SCANTAILOR_APP_PDFTEXTDIALOG_H_

#include <QDialog>
#include <QList>
#include <QStringList>

#include "PdfTextJob.h"

class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

/** Adds text to every PDF in a folder, a few books at a time. */
class PdfTextDialog : public QDialog {
  Q_OBJECT
 public:
  explicit PdfTextDialog(QWidget* parent = nullptr);

  void reject() override;

 private slots:
  void chooseSource();

  void chooseTarget();

  void chooseModel();

  void start();

  void stop();

  void showProgress();

 private:
  QStringList findBooks() const;

  QString targetFor(const QString& book) const;

  void startNext();

  void jobFinished(PdfTextJob* job, PdfTextJob::Result result, const QString& reason);

  void writeReport(const QString& book, const QString& result);

  void setRunning(bool running);

  void showModel();

  QString summary() const;

  QLineEdit* m_sourceEdit;
  QLineEdit* m_targetEdit;
  QLabel* m_modelLabel;
  QLabel* m_statusLabel;
  QProgressBar* m_progressBar;
  QPushButton* m_startButton;
  QPushButton* m_closeButton;
  QList<QPushButton*> m_chooseButtons;

  QString m_source;
  QString m_target;
  QStringList m_waiting;
  QList<PdfTextJob*> m_jobs;
  int m_done = 0;
  int m_already = 0;
  int m_hadText = 0;
  int m_failed = 0;
};

#endif  // ifndef SCANTAILOR_APP_PDFTEXTDIALOG_H_

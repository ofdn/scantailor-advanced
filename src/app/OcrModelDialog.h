// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_APP_OCRMODELDIALOG_H_
#define SCANTAILOR_APP_OCRMODELDIALOG_H_

#include <QDialog>

#include "OcrModels.h"
#include "ui_OcrModelDialog.h"

/**
 * Asks for the language and the model, and downloads the model if needed.
 */
class OcrModelDialog : public QDialog {
  Q_OBJECT
 public:
  explicit OcrModelDialog(QWidget* parent = nullptr);

  OcrModel model() const;

  void accept() override;

  void reject() override;

 protected:
  void showEvent(QShowEvent* event) override;

 private slots:
  void showModels();

  void showModel();

  void addFromFile();

  void addFromLink();

  void updateList();

  void modelReady(const OcrModel& model);

  void showFailure(const QString& reason);

 private:
  void showLanguages(const OcrModel& selected);

  void offerUpdate();

  void setBusy(const QString& text);

  void finish(const OcrModel& model);

  Ui::OcrModelDialog ui;
  OcrModels m_models;
  bool m_finishWhenReady = false;
  bool m_updateOffered = false;
};

#endif  // ifndef SCANTAILOR_APP_OCRMODELDIALOG_H_

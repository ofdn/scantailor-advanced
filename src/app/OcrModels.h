// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_APP_OCRMODELS_H_
#define SCANTAILOR_APP_OCRMODELS_H_

#include <QDate>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

struct OcrModel {
  QString repo;  // a tesseract-ocr repository, "included" or "own"
  QString path;
  QString sha;  // git blob hash
  qint64 size = 0;

  bool isNull() const { return path.isEmpty(); }

  QString id() const { return repo + "/" + path; }

  /** The name Tesseract knows it by, such as "ori". */
  QString name() const;

  QString language() const;

  /** The folder with the model file. */
  QString folder() const;

  QString file() const;

  bool isInstalled() const;

  /** False when the list has another version than the one on this computer. */
  bool isCurrent() const;

  QString title() const;

  QString source() const;

  QString description() const;
};

/**
 * The Tesseract models in the official repositories, the one that comes with
 * the app, and the ones people add. The list is in the resources and can be
 * updated from GitHub.
 */
class OcrModels : public QObject {
  Q_OBJECT
 public:
  explicit OcrModels(QObject* parent = nullptr);

  /** Language codes and names, sorted by name. */
  QList<QPair<QString, QString>> languages() const;

  QList<OcrModel> modelsFor(const QString& language) const;

  OcrModel find(const QString& id) const;

  QDate updated() const { return m_updated; }

  bool isBusy() const { return m_reply != nullptr; }

  void updateList();

  void download(const OcrModel& model);

  void downloadLink(const QString& link);

  /** Copies a .traineddata file into My models. Returns an empty model and sets the error on failure. */
  OcrModel addFile(const QString& path, QString* error);

  void cancel();

  static OcrModel chosen();

  static void setChosen(const OcrModel& model, bool always);

  static bool isAlwaysUsed();

  static QString languageName(const QString& language);

  static QString gitHash(const QByteArray& data);

  /** Turns a GitHub page address into the address of the file itself. */
  static QString fileAddress(const QString& link);

 signals:
  void listUpdated();

  void progress(qint64 received, qint64 total);

  void downloaded(const OcrModel& model);

  void failed(const QString& reason);

 private:
  bool readList(const QByteArray& json);

  void addOwnModels();

  void requestRepo(int index);

  QNetworkReply* get(const QString& address);

  bool finishReply(QByteArray* data);

  OcrModel store(OcrModel model, const QByteArray& data, QString* error);

  QList<OcrModel> m_models;
  QList<OcrModel> m_newModels;
  QDate m_updated;
  QNetworkAccessManager* m_network;
  QNetworkReply* m_reply = nullptr;
};

#endif  // ifndef SCANTAILOR_APP_OCRMODELS_H_

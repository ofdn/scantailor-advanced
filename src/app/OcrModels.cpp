// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "OcrModels.h"

#include <QCollator>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>

namespace {
const char* const INCLUDED = "included";
const char* const OWN = "own";
const char* const EXTENSION = ".traineddata";
const QStringList REPOS = {"tessdata_best", "tessdata_fast", "tessdata", "tessdata_contrib"};

const char* const MODEL_KEY = "ocr/model";
const char* const ALWAYS_KEY = "ocr/always_use_model";

QString includedFolder() {
#ifdef Q_OS_WIN
  return QCoreApplication::applicationDirPath() + "/ocr/tessdata";
#else
  return QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../Resources/tessdata");
#endif
}

QString userFolder() {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/ocr";
}

QByteArray readFile(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

const QJsonObject& names() {
  static const QJsonObject object(QJsonDocument::fromJson(readFile(":/ocr/names.json")).object());
  return object;
}

bool looksLikeModel(const QByteArray& data) {
  // the file starts with the number of parts in it, 24 in Tesseract 5
  return (data.size() > 1000) && (data[0] > 0) && (data[0] <= 40) && (data[1] == 0) && (data[2] == 0) && (data[3] == 0);
}
}  // namespace

QString OcrModel::name() const {
  return QFileInfo(path).completeBaseName();
}

QString OcrModel::language() const {
  const QJsonObject languages(names()["languages"].toObject());
  const QString base(path.startsWith("script/") ? path.chopped(int(qstrlen(EXTENSION))) : name());
  if (languages.contains(base)) {
    return base;
  }
  const QString code(base.left(3).toLower());
  if (languages.contains(code)) {
    return code;
  }
  return repo == OWN ? QString(OWN) : base;
}

QString OcrModel::folder() const {
  return repo == INCLUDED ? includedFolder() : QFileInfo(userFolder() + "/" + repo + "/" + path).path();
}

QString OcrModel::file() const {
  return folder() + "/" + QFileInfo(path).fileName();
}

bool OcrModel::isInstalled() const {
  return !isNull() && QFile::exists(file());
}

bool OcrModel::isCurrent() const {
  return sha.isEmpty() || (OcrModels::gitHash(readFile(file())) == sha);
}

QString OcrModel::source() const {
  return repo == INCLUDED ? OcrModels::tr("comes with the app") : repo == OWN ? OcrModels::tr("added by you") : repo;
}

QString OcrModel::title() const {
  if (repo == INCLUDED) {
    return OcrModels::tr("%1: old print, comes with the app").arg(name());
  }
  if (repo == OWN) {
    return OcrModels::tr("%1: added by you").arg(name());
  }
  if (repo == "tessdata_best") {
    return OcrModels::tr("Best: most accurate, slower");
  }
  if (repo == "tessdata_fast") {
    return OcrModels::tr("Fast: quicker, less accurate");
  }
  if (repo == "tessdata") {
    return OcrModels::tr("Standard: between best and fast");
  }
  const QString kind(path.section('/', -2, -2));
  return OcrModels::tr("Community: %1").arg(name())
         + (kind == "best" || kind.isEmpty() ? QString() : " (" + kind + ")");
}

QString OcrModel::description() const {
  if (repo == INCLUDED) {
    return OcrModels::tr(
        "For Odia letterpress print of the 19th and early 20th centuries. Made by Subhashish Panigrahi.");
  }
  if (repo == OWN) {
    return OcrModels::tr("A model from your own file or link.");
  }
  if (repo == "tessdata_contrib") {
    return names()["notes"].toObject()[path].toString(OcrModels::tr("Made by a community contributor."));
  }
  return OcrModels::tr("Official Tesseract model for modern print.");
}

OcrModels::OcrModels(QObject* parent) : QObject(parent), m_network(new QNetworkAccessManager(this)) {
  if (!readList(readFile(userFolder() + "/models.json"))) {
    readList(readFile(":/ocr/models.json"));
  }
  QJsonObject packaged(QJsonDocument::fromJson(readFile(":/ocr/models.json")).object());
  if (QDate::fromString(packaged["updated"].toString(), Qt::ISODate) > m_updated) {
    readList(readFile(":/ocr/models.json"));
  }
}

bool OcrModels::readList(const QByteArray& json) {
  const QJsonObject list(QJsonDocument::fromJson(json).object());
  const QJsonArray models(list["models"].toArray());
  if (models.isEmpty()) {
    return false;
  }
  m_updated = QDate::fromString(list["updated"].toString(), Qt::ISODate);
  m_models.clear();
  for (const QString& file : QDir(includedFolder()).entryList({QString("*") + EXTENSION}, QDir::Files)) {
    m_models << OcrModel{INCLUDED, file, QString(), 0};
  }
  for (const auto& value : models) {
    const QJsonObject item(value.toObject());
    const OcrModel model{item["repo"].toString(), item["path"].toString(), item["sha"].toString(),
                         item["size"].toVariant().toLongLong()};
    // page layout and equation data, not languages
    if ((model.name() != "osd") && (model.name() != "equ") && !model.path.contains("..")) {
      m_models << model;
    }
  }
  addOwnModels();
  return true;
}

void OcrModels::addOwnModels() {
  m_models.erase(
      std::remove_if(m_models.begin(), m_models.end(), [](const OcrModel& model) { return model.repo == OWN; }),
      m_models.end());
  for (const QString& file :
       QDir(userFolder() + "/" + OWN).entryList({QString("*") + EXTENSION}, QDir::Files, QDir::Name)) {
    m_models << OcrModel{OWN, file, QString(), 0};
  }
}

QList<QPair<QString, QString>> OcrModels::languages() const {
  QMap<QString, QString> found;
  for (const OcrModel& model : m_models) {
    found.insert(model.language(), languageName(model.language()));
  }
  QList<QPair<QString, QString>> result;
  for (auto it = found.cbegin(); it != found.cend(); ++it) {
    result << qMakePair(it.key(), it.value());
  }
  QCollator collator;
  std::sort(result.begin(), result.end(), [&collator](const auto& a, const auto& b) {
    const bool aIsScript = a.first.startsWith("script/");
    const bool bIsScript = b.first.startsWith("script/");
    return aIsScript != bIsScript ? bIsScript : collator.compare(a.second, b.second) < 0;
  });
  return result;
}

QList<OcrModel> OcrModels::modelsFor(const QString& language) const {
  QList<OcrModel> result;
  for (const OcrModel& model : m_models) {
    if (model.language() == language) {
      result << model;
    }
  }
  return result;
}

OcrModel OcrModels::find(const QString& id) const {
  for (const OcrModel& model : m_models) {
    if (model.id() == id) {
      return model;
    }
  }
  return OcrModel();
}

QString OcrModels::languageName(const QString& language) {
  return language == OWN ? tr("My models") : names()["languages"].toObject()[language].toString(language);
}

QString OcrModels::gitHash(const QByteArray& data) {
  QCryptographicHash hash(QCryptographicHash::Sha1);
  hash.addData("blob " + QByteArray::number(data.size()) + '\0');
  hash.addData(data);
  return hash.result().toHex();
}

QString OcrModels::fileAddress(const QString& link) {
  static const QRegularExpression page("^https://github\\.com/([^/]+/[^/]+)/(?:blob|raw)/(.+?)(?:[?#].*)?$");
  const QRegularExpressionMatch match(page.match(link.trimmed()));
  return match.hasMatch() ? "https://raw.githubusercontent.com/" + match.captured(1) + "/" + match.captured(2)
                          : link.trimmed();
}

QNetworkReply* OcrModels::get(const QString& address) {
  QNetworkRequest request{QUrl(address)};
  request.setHeader(QNetworkRequest::UserAgentHeader, "ScanTailor-Advanced");
  request.setTransferTimeout(30000);
  return m_network->get(request);
}

bool OcrModels::finishReply(QByteArray* data) {
  QNetworkReply* reply = m_reply;
  m_reply = nullptr;
  reply->deleteLater();
  if (reply->error() == QNetworkReply::OperationCanceledError && reply->property("canceled").toBool()) {
    return false;
  }
  if (reply->error() != QNetworkReply::NoError) {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 404) {
      emit failed(tr("There is no file at this address."));
    } else if ((status == 403) || (status == 429)) {
      emit failed(tr("GitHub is busy. Try again in an hour."));
    } else {
      emit failed(tr("Could not download. Check your internet connection.") + "\n\n" + reply->errorString());
    }
    return false;
  }
  *data = reply->readAll();
  return true;
}

void OcrModels::updateList() {
  if (!isBusy()) {
    m_newModels.clear();
    requestRepo(0);
  }
}

void OcrModels::requestRepo(int index) {
  m_reply = get("https://api.github.com/repos/tesseract-ocr/" + REPOS[index] + "/git/trees/main?recursive=1");
  connect(m_reply, &QNetworkReply::finished, this, [this, index]() {
    QByteArray data;
    if (!finishReply(&data)) {
      return;
    }
    const int before = m_newModels.size();
    for (const auto& value : QJsonDocument::fromJson(data).object()["tree"].toArray()) {
      const QJsonObject item(value.toObject());
      if (item["path"].toString().endsWith(EXTENSION)) {
        m_newModels << OcrModel{REPOS[index], item["path"].toString(), item["sha"].toString(),
                                item["size"].toVariant().toLongLong()};
      }
    }
    if (m_newModels.size() == before) {
      emit failed(tr("The new list could not be read. The old one is still in use."));
      return;
    }
    if (index + 1 < REPOS.size()) {
      requestRepo(index + 1);
      return;
    }

    QJsonArray models;
    for (const OcrModel& model : m_newModels) {
      models << QJsonObject{{"repo", model.repo}, {"path", model.path}, {"sha", model.sha}, {"size", model.size}};
    }
    const QByteArray json(
        QJsonDocument(QJsonObject{{"updated", QDate::currentDate().toString(Qt::ISODate)}, {"models", models}})
            .toJson(QJsonDocument::Compact));
    QDir().mkpath(userFolder());
    QSaveFile file(userFolder() + "/models.json");
    if (!file.open(QIODevice::WriteOnly) || (file.write(json) != json.size()) || !file.commit()) {
      emit failed(file.errorString());
      return;
    }
    readList(json);
    emit listUpdated();
  });
}

void OcrModels::download(const OcrModel& model) {
  if (isBusy()) {
    return;
  }
  m_reply = get("https://raw.githubusercontent.com/tesseract-ocr/" + model.repo + "/main/" + model.path);
  connect(m_reply, &QNetworkReply::downloadProgress, this, &OcrModels::progress);
  connect(m_reply, &QNetworkReply::finished, this, [this, model]() {
    QByteArray data;
    if (!finishReply(&data)) {
      return;
    }
    if (gitHash(data) != model.sha) {
      emit failed(tr("The downloaded file does not match the list. Update the list and try again."));
      return;
    }
    QString error;
    const OcrModel stored(store(model, data, &error));
    if (stored.isNull()) {
      emit failed(error);
    } else {
      emit downloaded(stored);
    }
  });
}

void OcrModels::downloadLink(const QString& link) {
  if (isBusy()) {
    return;
  }
  const QUrl url(fileAddress(link));
  if ((url.scheme() != "https") || !url.path().endsWith(EXTENSION)) {
    emit failed(tr("The link must start with https:// and end with .traineddata."));
    return;
  }
  // a link to an official model is the same as choosing it from the list
  const QString official("https://raw.githubusercontent.com/tesseract-ocr/");
  if (url.toString().startsWith(official)) {
    const OcrModel model(find(url.toString().mid(official.size()).replace("/main/", "/")));
    if (!model.isNull()) {
      download(model);
      return;
    }
  }
  m_reply = get(url.toString());
  connect(m_reply, &QNetworkReply::downloadProgress, this, &OcrModels::progress);
  connect(m_reply, &QNetworkReply::finished, this, [this, url]() {
    QByteArray data;
    if (!finishReply(&data)) {
      return;
    }
    QString error;
    const OcrModel stored(store(OcrModel{OWN, url.fileName(), QString(), 0}, data, &error));
    if (stored.isNull()) {
      emit failed(error);
    } else {
      addOwnModels();
      emit downloaded(stored);
    }
  });
}

OcrModel OcrModels::addFile(const QString& path, QString* error) {
  const OcrModel stored(store(OcrModel{OWN, QFileInfo(path).fileName(), QString(), 0}, readFile(path), error));
  addOwnModels();
  return stored;
}

OcrModel OcrModels::store(OcrModel model, const QByteArray& data, QString* error) {
  if (!looksLikeModel(data)) {
    *error = tr("This is not a Tesseract model.");
    return OcrModel();
  }
  if (model.repo == OWN) {
    // Tesseract reads + as a separator between languages
    static const QRegularExpression unsafe("[^\\w.-]");
    model.path = QFileInfo(model.path).completeBaseName().replace(unsafe, "_") + EXTENSION;
  }
  QDir().mkpath(model.folder());
  // Tesseract needs this font next to the model to write a PDF
  const QString font(model.folder() + "/pdf.ttf");
  if (!QFile::exists(font)) {
    QFile::copy(includedFolder() + "/pdf.ttf", font);
  }
  QSaveFile file(model.file());
  if (!file.open(QIODevice::WriteOnly) || (file.write(data) != data.size()) || !file.commit()) {
    *error = file.errorString();
    return OcrModel();
  }
  return model;
}

void OcrModels::cancel() {
  if (m_reply) {
    m_reply->setProperty("canceled", true);
    m_reply->abort();
  }
}

OcrModel OcrModels::chosen() {
  const QString id(QSettings().value(MODEL_KEY, QString(INCLUDED) + "/ori_histv3" + EXTENSION).toString());
  return OcrModel{id.section('/', 0, 0), id.section('/', 1), QString(), 0};
}

void OcrModels::setChosen(const OcrModel& model, bool always) {
  QSettings settings;
  settings.setValue(MODEL_KEY, model.id());
  settings.setValue(ALWAYS_KEY, always);
}

bool OcrModels::isAlwaysUsed() {
  return QSettings().value(ALWAYS_KEY, false).toBool();
}

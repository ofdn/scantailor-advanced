// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_APP_IMAGEPDF_H_
#define SCANTAILOR_APP_IMAGEPDF_H_

#include <QByteArray>
#include <QList>
#include <QSaveFile>
#include <QString>

class QImage;

/** Writes page images to a PDF, one a page, with no text. */
class ImagePdf {
 public:
  explicit ImagePdf(const QString& path);

  bool addPage(const QImage& image);

  bool finish();

  QString error() const { return m_file.errorString(); }

 private:
  int addObject(const QByteArray& body);

  void writeObject(int number, const QByteArray& body);

  QSaveFile m_file;
  QList<qint64> m_offsets;
  QList<int> m_pages;
};

#endif  // ifndef SCANTAILOR_APP_IMAGEPDF_H_

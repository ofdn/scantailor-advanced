// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ImagePdf.h"

#include <tiffio.h>

#include <QBuffer>
#include <QImage>
#include <cstdio>
#include <vector>

namespace {
const int CATALOG = 1;
const int PAGES = 2;
const int JPEG_QUALITY = 85;

tsize_t readBuffer(thandle_t buffer, tdata_t data, tsize_t size) {
  return static_cast<QBuffer*>(buffer)->read(static_cast<char*>(data), size);
}

tsize_t writeBuffer(thandle_t buffer, tdata_t data, tsize_t size) {
  return static_cast<QBuffer*>(buffer)->write(static_cast<const char*>(data), size);
}

toff_t seekBuffer(thandle_t handle, toff_t offset, int whence) {
  auto* buffer = static_cast<QBuffer*>(handle);
  const qint64 from = (whence == SEEK_CUR) ? buffer->pos() : (whence == SEEK_END) ? buffer->size() : 0;
  buffer->seek(from + static_cast<qint64>(offset));
  return buffer->pos();
}

int closeBuffer(thandle_t) {
  return 0;
}

toff_t bufferSize(thandle_t buffer) {
  return static_cast<QBuffer*>(buffer)->size();
}

/** CCITT Group 4 data, where a set bit is black. */
QByteArray faxData(const QImage& page) {
  QImage image(page.convertToFormat(QImage::Format_Mono));
  if (qGray(image.color(0)) < qGray(image.color(1))) {
    image.invertPixels();
  }

  QBuffer buffer;
  buffer.open(QIODevice::ReadWrite);
  TIFF* tif = TIFFClientOpen("page", "wBm", &buffer, readBuffer, writeBuffer, seekBuffer, closeBuffer, bufferSize,
                             nullptr, nullptr);
  if (!tif) {
    return QByteArray();
  }
  TIFFSetField(tif, TIFFTAG_IMAGEWIDTH, static_cast<uint32_t>(image.width()));
  TIFFSetField(tif, TIFFTAG_IMAGELENGTH, static_cast<uint32_t>(image.height()));
  TIFFSetField(tif, TIFFTAG_ROWSPERSTRIP, static_cast<uint32_t>(image.height()));
  TIFFSetField(tif, TIFFTAG_BITSPERSAMPLE, 1);
  TIFFSetField(tif, TIFFTAG_SAMPLESPERPIXEL, 1);
  TIFFSetField(tif, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_MINISWHITE);
  TIFFSetField(tif, TIFFTAG_COMPRESSION, COMPRESSION_CCITTFAX4);

  bool ok = true;
  std::vector<uchar> line((image.width() + 7) / 8);
  for (int y = 0; ok && (y < image.height()); ++y) {
    std::copy_n(image.constScanLine(y), line.size(), line.begin());
    ok = TIFFWriteScanline(tif, line.data(), y) == 1;
  }
  QByteArray data;
  if (ok && TIFFFlushData(tif)) {
    data = buffer.data().mid(TIFFGetStrileOffset(tif, 0), TIFFGetStrileByteCount(tif, 0));
  }
  TIFFClose(tif);
  return data;
}

QByteArray jpegData(const QImage& image) {
  QByteArray data;
  QBuffer buffer(&data);
  buffer.open(QIODevice::WriteOnly);
  return image.save(&buffer, "JPG", JPEG_QUALITY) ? data : QByteArray();
}

QByteArray points(int pixels, int dotsPerMeter) {
  return QByteArray::number(pixels / (dotsPerMeter * 0.0254) * 72, 'f', 2);
}

QByteArray stream(const QByteArray& entries, const QByteArray& data) {
  return "<< " + entries + " /Length " + QByteArray::number(data.size()) + " >>\nstream\n" + data + "\nendstream";
}
}  // namespace

ImagePdf::ImagePdf(const QString& path) : m_file(path), m_offsets({0, 0}) {
  if (m_file.open(QIODevice::WriteOnly)) {
    m_file.write("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
  }
}

bool ImagePdf::addPage(const QImage& image) {
  const bool blackAndWhite = image.depth() == 1;
  const bool gray = blackAndWhite || image.isGrayscale();
  const QByteArray data(
      blackAndWhite ? faxData(image)
                    : jpegData(image.convertToFormat(gray ? QImage::Format_Grayscale8 : QImage::Format_RGB888)));
  if (data.isEmpty()) {
    return false;
  }

  const QByteArray pixelWidth(QByteArray::number(image.width()));
  const QByteArray pixelHeight(QByteArray::number(image.height()));
  QByteArray entries("/Type /XObject /Subtype /Image /Width " + pixelWidth + " /Height " + pixelHeight);
  entries += gray ? " /ColorSpace /DeviceGray" : " /ColorSpace /DeviceRGB";
  if (blackAndWhite) {
    entries += " /BitsPerComponent 1 /Filter /CCITTFaxDecode /DecodeParms << /K -1 /Columns " + pixelWidth + " /Rows "
               + pixelHeight + " >>";
  } else {
    entries += " /BitsPerComponent 8 /Filter /DCTDecode";
  }

  const QByteArray width(points(image.width(), image.dotsPerMeterX()));
  const QByteArray height(points(image.height(), image.dotsPerMeterY()));
  const QByteArray picture(QByteArray::number(addObject(stream(entries, data))));
  const QByteArray content(
      QByteArray::number(addObject(stream("", "q " + width + " 0 0 " + height + " 0 0 cm /Page Do Q"))));
  m_pages << addObject("<< /Type /Page /Parent " + QByteArray::number(PAGES) + " 0 R /MediaBox [0 0 " + width + " "
                       + height + "] /Resources << /XObject << /Page " + picture + " 0 R >> >> /Contents " + content
                       + " 0 R >>");
  return m_file.error() == QFileDevice::NoError;
}

bool ImagePdf::finish() {
  QByteArray pages;
  for (int page : m_pages) {
    pages += QByteArray::number(page) + " 0 R ";
  }
  writeObject(CATALOG, "<< /Type /Catalog /Pages " + QByteArray::number(PAGES) + " 0 R >>");
  writeObject(PAGES, "<< /Type /Pages /Kids [ " + pages + "] /Count " + QByteArray::number(m_pages.size()) + " >>");

  const qint64 start = m_file.pos();
  const QByteArray size(QByteArray::number(m_offsets.size() + 1));
  m_file.write("xref\n0 " + size + "\n0000000000 65535 f \n");
  for (qint64 offset : m_offsets) {
    m_file.write(QByteArray::number(offset).rightJustified(10, '0') + " 00000 n \n");
  }
  m_file.write("trailer\n<< /Size " + size + " /Root " + QByteArray::number(CATALOG) + " 0 R >>\nstartxref\n"
               + QByteArray::number(start) + "\n%%EOF\n");
  return m_file.commit();
}

int ImagePdf::addObject(const QByteArray& body) {
  m_offsets << 0;
  writeObject(m_offsets.size(), body);
  return m_offsets.size();
}

void ImagePdf::writeObject(int number, const QByteArray& body) {
  m_offsets[number - 1] = m_file.pos();
  m_file.write(QByteArray::number(number) + " 0 obj\n" + body + "\nendobj\n");
}

// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "ColoredInkRemover.h"

#include <BinaryImage.h>
#include <Morphology.h>
#include <SeedFill.h>

#include <QImage>
#include <algorithm>
#include <vector>

using namespace imageproc;

namespace output {
namespace {
const uint32_t LEFTMOST_BIT = uint32_t(1) << 31;

// Local paper colour: the 80th percentile of each channel around every point of a small copy.
QImage paperColor(const QImage& image) {
  const QImage small(image.scaled(std::max(1, image.width() / 32), std::max(1, image.height() / 32),
                                  Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
  QImage paper(small.size(), QImage::Format_RGB32);
  std::vector<int> channels[3];
  for (int y = 0; y < small.height(); ++y) {
    for (int x = 0; x < small.width(); ++x) {
      for (std::vector<int>& values : channels) {
        values.clear();
      }
      for (int ny = std::max(0, y - 4); ny <= std::min(small.height() - 1, y + 4); ++ny) {
        for (int nx = std::max(0, x - 4); nx <= std::min(small.width() - 1, x + 4); ++nx) {
          const QRgb pixel = small.pixel(nx, ny);
          channels[0].push_back(qRed(pixel));
          channels[1].push_back(qGreen(pixel));
          channels[2].push_back(qBlue(pixel));
        }
      }
      int level[3];
      for (int i = 0; i < 3; ++i) {
        const auto nth = channels[i].begin() + (channels[i].size() - 1) * 4 / 5;
        std::nth_element(channels[i].begin(), nth, channels[i].end());
        level[i] = *nth;
      }
      paper.setPixel(x, y, qRgb(level[0], level[1], level[2]));
    }
  }
  return paper.scaled(image.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
      .convertToFormat(QImage::Format_RGB32);
}
}  // namespace

QImage removeColoredInk(const QImage& image) {
  if (image.isNull()) {
    return image;
  }
  QImage result(image.convertToFormat(QImage::Format_RGB32));
  const QImage paper(paperColor(result));
  const int width = result.width();
  const int height = result.height();

  BinaryImage ink(width, height, WHITE);
  BinaryImage notDark(width, height, WHITE);
  for (int y = 0; y < height; ++y) {
    const auto* src = reinterpret_cast<const QRgb*>(result.constScanLine(y));
    const auto* bg = reinterpret_cast<const QRgb*>(paper.constScanLine(y));
    uint32_t* inkLine = ink.data() + y * ink.wordsPerLine();
    uint32_t* notDarkLine = notDark.data() + y * notDark.wordsPerLine();
    for (int x = 0; x < width; ++x) {
      // relative to the paper, so that brown paper counts as white
      const float r = float(qRed(src[x])) / std::max(1, qRed(bg[x]));
      const float g = float(qGreen(src[x])) / std::max(1, qGreen(bg[x]));
      const float b = float(qBlue(src[x])) / std::max(1, qBlue(bg[x]));
      const float brightest = std::max({r, g, b});
      const float saturation = (brightest - std::min({r, g, b})) / std::max(brightest, 0.01f);
      // faded black print and stains are yellow to brown
      const bool warm = (r >= g) && (g >= b - 0.04f);
      const bool colored = warm ? ((saturation > 0.5f) && (g - b < 0.12f)) : (saturation > 0.16f);
      const uint32_t bit = LEFTMOST_BIT >> (x & 31);
      if (colored && (brightest > 0.33f)) {
        inkLine[x >> 5] |= bit;
      }
      if (brightest > 0.45f) {
        notDarkLine[x >> 5] |= bit;
      }
    }
  }

  // Single coloured pixels are camera noise.
  ink = seedFill(openBrick(ink, QSize(3, 3)), ink, CONN4);
  const BinaryImage halo(dilateBrick(ink, QSize(5, 5)));

  for (int y = 0; y < height; ++y) {
    auto* dst = reinterpret_cast<QRgb*>(result.scanLine(y));
    const auto* bg = reinterpret_cast<const QRgb*>(paper.constScanLine(y));
    const uint32_t* inkLine = ink.data() + y * ink.wordsPerLine();
    const uint32_t* haloLine = halo.data() + y * halo.wordsPerLine();
    const uint32_t* notDarkLine = notDark.data() + y * notDark.wordsPerLine();
    for (int x = 0; x < width; ++x) {
      const int word = x >> 5;
      if ((inkLine[word] | (haloLine[word] & notDarkLine[word])) & (LEFTMOST_BIT >> (x & 31))) {
        dst[x] = bg[x];
      }
    }
  }
  return result;
}
}  // namespace output

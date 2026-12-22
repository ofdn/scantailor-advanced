// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "BookPhoto.h"

#include <QColor>
#include <QImage>
#include <QPainter>
#include <QRect>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "FilterData.h"

namespace {
const int SMALL_SIDE = 600;
const int FRAME_RADIUS = 6;

struct Area {
  QRect box;
  int pixels = 0;
  long red = 0, green = 0, blue = 0;

  QColor color() const { return QColor(int(red / pixels), int(green / pixels), int(blue / pixels)); }
};

QImage shrink(const QImage& image) {
  const double scale = std::min(1.0, double(SMALL_SIDE) / std::max(image.width(), image.height()));
  const QSize size(std::max(1, qRound(image.width() * scale)), std::max(1, qRound(image.height() * scale)));
  return image.convertToFormat(QImage::Format_RGB32)
      .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
      .convertToFormat(QImage::Format_RGB32);
}

QRect scaled(const QRect& rect, const QSize& from, const QSize& to) {
  const double x = double(to.width()) / from.width();
  const double y = double(to.height()) / from.height();
  const QPoint topLeft(int(std::floor(rect.left() * x)), int(std::floor(rect.top() * y)));
  const QPoint bottomRight(int(std::ceil((rect.right() + 1) * x)) - 1, int(std::ceil((rect.bottom() + 1) * y)) - 1);
  return QRect(topLeft, bottomRight).intersected(QRect(QPoint(0, 0), to));
}

int difference(QRgb a, QRgb b) {
  return std::max({std::abs(qRed(a) - qRed(b)), std::abs(qGreen(a) - qGreen(b)), std::abs(qBlue(a) - qBlue(b))});
}

/** Connected areas of pixels in the mask. joined() tells if two neighbours belong together. */
std::vector<Area> findAreas(const QImage& image,
                            const std::vector<char>& mask,
                            const std::function<bool(QRgb, QRgb)>& joined) {
  const int width = image.width();
  const int height = image.height();
  std::vector<char> seen(mask.size(), 0);
  std::vector<Area> areas;
  std::vector<QPoint> todo;
  for (int start = 0; start < int(mask.size()); ++start) {
    if (!mask[start] || seen[start]) {
      continue;
    }
    Area area;
    seen[start] = 1;
    todo.assign(1, QPoint(start % width, start / width));
    while (!todo.empty()) {
      const QPoint p(todo.back());
      todo.pop_back();
      const QRgb color = image.pixel(p);
      ++area.pixels;
      area.box |= QRect(p, p);
      area.red += qRed(color);
      area.green += qGreen(color);
      area.blue += qBlue(color);
      for (const QPoint& step : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
        const QPoint next(p + step);
        if ((next.x() < 0) || (next.y() < 0) || (next.x() >= width) || (next.y() >= height)) {
          continue;
        }
        const int index = next.y() * width + next.x();
        if (mask[index] && !seen[index] && joined(color, image.pixel(next))) {
          seen[index] = 1;
          todo.push_back(next);
        }
      }
    }
    areas.push_back(area);
  }
  return areas;
}

/** Removes everything thinner than 2 * radius + 1. */
std::vector<char> openMask(std::vector<char> mask, int width, int height, int radius) {
  for (const char kept : {0, 1}) {
    for (const bool horizontal : {true, false}) {
      std::vector<char> result(mask);
      const int step = horizontal ? 1 : width;
      const int length = horizontal ? width : height;
      for (int line = 0; line < (horizontal ? height : width); ++line) {
        const int first = horizontal ? line * width : line;
        for (int i = 0; i < length; ++i) {
          if (mask[first + i * step] == kept) {
            for (int j = std::max(0, i - radius); j <= std::min(length - 1, i + radius); ++j) {
              result[first + j * step] = kept;
            }
          }
        }
      }
      mask.swap(result);
    }
  }
  return mask;
}

int gapBetween(const QRect& a, const QRect& b) {
  const int x = std::max({0, a.left() - b.right(), b.left() - a.right()});
  const int y = std::max({0, a.top() - b.bottom(), b.top() - a.bottom()});
  return std::max(x, y);
}

/** Fills gaps up to 2 * radius wide. */
std::vector<char> closeMask(std::vector<char> mask, int width, int height, int radius) {
  const auto invert = [&mask]() { std::transform(mask.begin(), mask.end(), mask.begin(), [](char c) { return !c; }); };
  invert();
  mask = openMask(mask, width, height, radius);
  invert();
  return mask;
}

/** Areas from the largest to the smallest. */
std::vector<Area> findLightAreas(const QImage& image, const std::vector<char>& mask) {
  std::vector<Area> areas(findAreas(image, mask, [](QRgb, QRgb) { return true; }));
  std::sort(areas.begin(), areas.end(), [](const Area& a, const Area& b) { return a.pixels > b.pixels; });
  return areas;
}

bool looksLikePage(const Area& area, const QImage& image) {
  const double boxArea = double(area.box.width()) * area.box.height();
  return (boxArea >= 0.12 * image.width() * image.height()) && (area.pixels >= 0.4 * boxArea);
}

/**
 * Widens the page to the paper outside a printed frame. A frame has paper on
 * opposite sides; paper on one side only is more likely the facing page.
 */
QRect addPaperOutsideFrame(const QRect& page, const QRect& whole, const QSize& photo) {
  if (!whole.contains(page) || (whole.width() > 1.4 * page.width()) || (whole.height() > 1.4 * page.height())) {
    return page;
  }
  const bool left = (page.left() - whole.left() > 2) || (page.left() <= 2);
  const bool right = (whole.right() - page.right() > 2) || (page.right() >= photo.width() - 3);
  const bool top = (page.top() - whole.top() > 2) || (page.top() <= 2);
  const bool bottom = (whole.bottom() - page.bottom() > 2) || (page.bottom() >= photo.height() - 3);
  QRect result(page);
  if (left && right) {
    result.setLeft(whole.left());
    result.setRight(whole.right());
  }
  if (top && bottom) {
    result.setTop(whole.top());
    result.setBottom(whole.bottom());
  }
  return result;
}

int countStrongColors(const std::vector<Area>& patches) {
  std::vector<int> hues;
  for (const Area& patch : patches) {
    const QColor color(patch.color());
    const int strength = std::max({color.red(), color.green(), color.blue()})
                         - std::min({color.red(), color.green(), color.blue()});
    if ((strength < 50) || (color.hsvSaturation() < 110)) {
      continue;
    }
    const int hue = color.hsvHue();
    const bool isNew = std::none_of(hues.begin(), hues.end(), [hue](int other) {
      const int distance = std::abs(hue - other);
      return std::min(distance, 360 - distance) < 20;
    });
    if (isNew) {
      hues.push_back(hue);
    }
  }
  return int(hues.size());
}
}  // namespace

QRect BookPhoto::findColorChart(const QImage& image) {
  if (image.isNull() || image.isGrayscale()) {
    return QRect();
  }
  const QImage small(shrink(image));
  const int width = small.width();
  const int height = small.height();

  std::vector<char> flat(size_t(width) * height, 0);
  for (int y = 1; y + 1 < height; ++y) {
    for (int x = 1; x + 1 < width; ++x) {
      const QRgb color = small.pixel(x, y);
      flat[y * width + x] = (difference(color, small.pixel(x + 1, y)) < 14) && (difference(color, small.pixel(x - 1, y)) < 14)
                            && (difference(color, small.pixel(x, y + 1)) < 14)
                            && (difference(color, small.pixel(x, y - 1)) < 14);
    }
  }

  std::vector<Area> patches;
  for (const Area& area : findAreas(small, flat, [](QRgb a, QRgb b) { return difference(a, b) < 10; })) {
    const int shortSide = std::min(area.box.width(), area.box.height());
    const int longSide = std::max(area.box.width(), area.box.height());
    if ((shortSide >= 6) && (longSide <= 4 * shortSide) && (area.pixels >= 0.75 * area.box.width() * area.box.height())
        && (area.pixels <= 0.04 * width * height)) {
      patches.push_back(area);
    }
  }

  // patches of about the same size, side by side
  std::vector<char> used(patches.size(), 0);
  QRect chart;
  int mostColors = 3;
  for (size_t first = 0; first < patches.size(); ++first) {
    if (used[first]) {
      continue;
    }
    std::vector<Area> group(1, patches[first]);
    used[first] = 1;
    for (size_t i = 0; i < group.size(); ++i) {
      const QRect box(group[i].box);
      const int side = std::min(box.width(), box.height());
      for (size_t j = 0; j < patches.size(); ++j) {
        const QRect& other = patches[j].box;
        const int otherSide = std::min(other.width(), other.height());
        if (!used[j] && (std::max(side, otherSide) <= 2 * std::min(side, otherSide))
            && (gapBetween(box, other) <= std::max(4, side / 2))) {
          used[j] = 1;
          group.push_back(patches[j]);
        }
      }
    }
    const int colors = countStrongColors(group);
    if (colors > mostColors) {
      mostColors = colors;
      chart = QRect();
      for (const Area& patch : group) {
        chart |= patch.box;
      }
    }
  }
  if (chart.isNull()) {
    return QRect();
  }
  return scaled(chart.adjusted(-2, -2, 2, 2).intersected(small.rect()), small.size(), image.size());
}

QRect BookPhoto::findPage(const QImage& image, const QRect& chart) {
  if (image.isNull()) {
    return QRect();
  }
  const QImage small(shrink(image));
  const int width = small.width();
  const int height = small.height();
  const QRect smallChart(chart.isNull() ? QRect() : scaled(chart, image.size(), small.size()));

  // The background is what lies along the edges of the photo.
  std::vector<QRgb> edge;
  int edgeCount = 0;
  const int border = std::max(2, std::min(width, height) / 40);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const bool atEdge = (x < border) || (y < border) || (x >= width - border) || (y >= height - border);
      if (atEdge && !smallChart.contains(x, y)) {
        ++edgeCount;
        if (qGray(small.pixel(x, y)) < 60) {
          edge.push_back(small.pixel(x, y));
        }
      }
    }
  }
  if (edge.size() < 0.4 * edgeCount) {
    return QRect();
  }
  std::nth_element(edge.begin(), edge.begin() + edge.size() / 2, edge.end(),
                   [](QRgb a, QRgb b) { return qGray(a) < qGray(b); });
  const QRgb background = edge[edge.size() / 2];

  std::vector<int> differences;
  std::vector<int> all(size_t(width) * height, 0);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (!smallChart.contains(x, y)) {
        const int d = difference(small.pixel(x, y), background);
        all[y * width + x] = d;
        if (d > 25) {
          differences.push_back(d);
        }
      }
    }
  }
  if (differences.empty()) {
    return QRect();
  }
  std::nth_element(differences.begin(), differences.begin() + differences.size() / 2, differences.end());
  const int threshold = std::clamp(differences[differences.size() / 2] / 3, 18, 45);

  std::vector<char> mask(all.size());
  std::transform(all.begin(), all.end(), mask.begin(), [threshold](int d) { return char(d > threshold); });
  // a thick printed frame can cut the edge of the paper off from the rest
  const std::vector<Area> joined(findLightAreas(
      small, openMask(closeMask(mask, width, height, FRAME_RADIUS), width, height, 4)));
  const std::vector<Area> areas(findLightAreas(small, openMask(mask, width, height, 4)));
  if (joined.empty() || areas.empty() || !looksLikePage(joined[0], small)) {
    return QRect();
  }
  const QRect whole(joined[0].box);
  QRect page(areas[0].box);
  if (!looksLikePage(areas[0], small)) {
    page = whole;
  } else if ((areas.size() > 1) && (areas[1].pixels > 0.6 * areas[0].pixels)
             && (std::min(page.bottom(), areas[1].box.bottom()) - std::max(page.top(), areas[1].box.top())
                 > 0.8 * page.height())
             && (gapBetween(page, areas[1].box) < width / 12)) {
    // both pages of an open book with a dark gutter
    page |= areas[1].box;
  } else {
    page = addPaperOutsideFrame(page, whole, small.size());
  }
  return scaled(page, small.size(), image.size());
}

QRectF BookPhoto::findPage(const FilterData& data) {
  const QRectF area(data.xform().resultingRect());
  if (area.isEmpty() || !data.isBlackOnWhite()) {
    return QRectF();
  }
  const QImage small(shrink(data.origImage()));

  // deskewing leaves empty corners, which should look like the background
  std::vector<QRgb> edge;
  for (int x = 0; x < small.width(); ++x) {
    edge.push_back(small.pixel(x, 0));
    edge.push_back(small.pixel(x, small.height() - 1));
  }
  std::nth_element(edge.begin(), edge.begin() + edge.size() / 2, edge.end(),
                   [](QRgb a, QRgb b) { return qGray(a) < qGray(b); });

  const double scale = SMALL_SIDE / std::max(area.width(), area.height());
  QImage upright(qCeil(area.width() * scale), qCeil(area.height() * scale), QImage::Format_RGB32);
  upright.fill(QColor(edge[edge.size() / 2]));
  {
    QTransform transform;
    transform.scale(double(data.origImage().width()) / small.width(), double(data.origImage().height()) / small.height());
    transform *= data.xform().transform();
    transform *= QTransform::fromTranslate(-area.left(), -area.top());
    transform *= QTransform::fromScale(scale, scale);
    QPainter painter(&upright);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setTransform(transform);
    painter.drawImage(0, 0, small);
  }

  const QRect page(findPage(upright, findColorChart(upright)));
  if (page.isNull()) {
    return QRectF();
  }
  return QRectF(area.left() + page.left() / scale, area.top() + page.top() / scale, page.width() / scale,
                page.height() / scale)
      .intersected(area);
}

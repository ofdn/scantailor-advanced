// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "NonTextMarkRemover.h"

#include <BinaryImage.h>
#include <ConnComp.h>
#include <ConnCompEraserExt.h>
#include <Dpi.h>
#include <RasterOp.h>

#include <QRect>
#include <algorithm>
#include <numeric>
#include <vector>

using namespace imageproc;

namespace output {
namespace {
struct Mark {
  QRect box;
  int pixels;
};

int gapX(const QRect& a, const QRect& b) {
  return std::max({0, a.left() - b.right(), b.left() - a.right()});
}

int gapY(const QRect& a, const QRect& b) {
  return std::max({0, a.top() - b.bottom(), b.top() - a.bottom()});
}

/** The usual letter height. Big letters and pictures count no more than small ones. */
double letterHeight(const std::vector<Mark>& marks, const double mm) {
  std::vector<int> heights;
  for (const Mark& mark : marks) {
    if ((mark.box.height() > 1.3 * mm) && (mark.box.height() < 7 * mm) && (mark.box.width() < 12 * mm)) {
      heights.push_back(mark.box.height());
    }
  }
  if (heights.size() < 20) {
    return 2.5 * mm;
  }
  std::nth_element(heights.begin(), heights.begin() + heights.size() / 2, heights.end());
  return heights[heights.size() / 2];
}

/** A filled spot, unlike a stroke or a ring. */
bool isSpot(const Mark& mark, const double letter) {
  const int shortSide = std::min(mark.box.width(), mark.box.height());
  const int longSide = std::max(mark.box.width(), mark.box.height());
  return (shortSide > 0.15 * letter) && (longSide < 1.8 * letter) && (longSide < 1.5 * shortSide)
         && (mark.pixels > 0.6 * shortSide * longSide);
}

/** Dots in a row, such as those that lead to a page number. */
bool isInRow(const Mark& mark, const std::vector<Mark>& marks, const double letter) {
  const auto similar = [&](const Mark& other) {
    return (std::abs(other.box.center().y() - mark.box.center().y()) < 0.1 * letter)
           && (gapX(mark.box, other.box) < 1.5 * letter)
           && (std::abs(other.box.width() - mark.box.width()) < 0.15 * letter)
           && (std::abs(other.box.height() - mark.box.height()) < 0.15 * letter);
  };
  return std::count_if(marks.begin(), marks.end(), similar) > 2;
}

/** Joins marks that are close to each other, such as the parts of a broken letter or word. */
std::vector<int> groupMarks(const std::vector<Mark>& marks, const int reachX, const int reachY) {
  std::vector<int> group(marks.size());
  std::iota(group.begin(), group.end(), 0);
  const auto root = [&group](int i) {
    while (group[i] != i) {
      i = group[i] = group[group[i]];
    }
    return i;
  };
  // marks are sorted by the left side
  for (size_t i = 0; i < marks.size(); ++i) {
    for (size_t j = i + 1; j < marks.size() && marks[j].box.left() - marks[i].box.right() <= reachX; ++j) {
      if (gapY(marks[i].box, marks[j].box) <= reachY) {
        group[root(int(j))] = root(int(i));
      }
    }
  }
  for (size_t i = 0; i < group.size(); ++i) {
    group[i] = root(int(i));
  }
  return group;
}
}  // namespace

void removeNonTextMarks(BinaryImage& image, const Dpi& dpi) {
  const double mm = std::min(dpi.horizontal(), dpi.vertical()) / 25.4;

  std::vector<Mark> marks;
  {
    ConnCompEraserExt eraser(image, CONN8);
    for (ConnComp cc = eraser.nextConnComp(); !cc.isNull(); cc = eraser.nextConnComp()) {
      marks.push_back({cc.rect(), cc.pixCount()});
    }
  }
  std::sort(marks.begin(), marks.end(), [](const Mark& a, const Mark& b) { return a.box.left() < b.box.left(); });

  const double letter = letterHeight(marks, mm);
  const std::vector<int> group(groupMarks(marks, int(0.3 * letter), int(0.2 * letter)));
  std::vector<QRect> boxes(marks.size());
  std::vector<char> onlySpots(marks.size(), 1);
  for (size_t i = 0; i < marks.size(); ++i) {
    boxes[group[i]] |= marks[i].box;
    onlySpots[group[i]] &= isSpot(marks[i], letter) && !isInRow(marks[i], marks, letter);
  }

  std::vector<QRect> words;
  std::vector<QRect> small;
  for (size_t i = 0; i < boxes.size(); ++i) {
    const QRect& box = boxes[i];
    if (box.isNull()) {
      continue;
    }
    const bool isSmall = std::max(box.width(), box.height()) < 0.75 * letter;
    if (onlySpots[i] || (isSmall && !isInRow({box, 0}, marks, letter))) {
      small.push_back(box);
    } else {
      words.push_back(box);
    }
  }

  std::vector<QRect> stray;
  for (const QRect& box : small) {
    const bool nearWord = std::any_of(words.begin(), words.end(), [&](const QRect& word) {
      return (gapX(box, word) < 2 * letter) && (gapY(box, word) < 0.15 * letter);
    });
    if (!nearWord) {
      stray.push_back(box);
    }
  }
  if (stray.empty()) {
    return;
  }

  ConnCompEraserExt eraser(image, CONN8);
  for (ConnComp cc = eraser.nextConnComp(); !cc.isNull(); cc = eraser.nextConnComp()) {
    const bool isStray
        = std::any_of(stray.begin(), stray.end(), [&cc](const QRect& box) { return box.contains(cc.rect()); });
    if (isStray) {
      const BinaryImage mark(eraser.computeConnCompImage());
      rasterOp<RopSubtract<RopDst, RopSrc>>(image, cc.rect(), mark, QPoint(0, 0));
    }
  }
}
}  // namespace output

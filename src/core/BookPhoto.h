// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_CORE_BOOKPHOTO_H_
#define SCANTAILOR_CORE_BOOKPHOTO_H_

class FilterData;
class QImage;
class QRect;
class QRectF;

/**
 * Finds the parts of a photo of a book on a dark background.
 */
class BookPhoto {
 public:
  /**
   * Charts differ in size and layout, but all have flat patches of several
   * strong colors next to each other. Returns a null rect if there is none.
   */
  static QRect findColorChart(const QImage& image);

  /**
   * The page, or both pages of an open book, without the color chart. Returns
   * a null rect if the background isn't dark or nothing on it looks like a page.
   */
  static QRect findPage(const QImage& image, const QRect& chart);

  /** The same in the coordinates of the transformed image. */
  static QRectF findPage(const FilterData& data);
};

#endif  // ifndef SCANTAILOR_CORE_BOOKPHOTO_H_

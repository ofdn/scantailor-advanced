// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include <BookPhoto.h>
#include <FilterData.h>
#include <TaskStatus.h>
#include <filters/select_content/ContentBoxFinder.h>
#include <filters/select_content/PageFinder.h>

#include <QImage>
#include <QPainter>
#include <boost/test/unit_test.hpp>
#include <cstdlib>

namespace Tests {
using namespace select_content;

namespace {
class NoStatus : public TaskStatus {
 public:
  void cancel() override {}
  bool isCancelled() const override { return false; }
  void throwIfCancelled() const override {}
};

QImage blank(const QColor& color) {
  QImage image(1200, 1000, QImage::Format_RGB32);
  image.setDotsPerMeterX(5906);
  image.setDotsPerMeterY(5906);
  image.fill(color);
  return image;
}

void drawLines(QPainter& painter, const QRect& area) {
  for (int y = area.top(); y + 10 < area.bottom(); y += 30) {
    for (int x = area.left(); x + 12 < area.right(); x += 18) {
      painter.fillRect(x, y, 12, 10, Qt::black);
    }
  }
}

// a page on black, with a colour chart to its right
QImage bookPhoto(const QRect& page) {
  QImage image(blank(QColor(15, 15, 15)));
  QPainter painter(&image);
  painter.fillRect(page, QColor(215, 200, 170));
  drawLines(painter, page.adjusted(80, 90, -80, -90));
  for (int i = 0; i < 6; ++i) {
    painter.fillRect(900, 60 + i * 140, 110, 100, i % 2 ? Qt::white : Qt::yellow);
  }
  return image;
}

bool near(const QRectF& a, const QRectF& b, double by) {
  return std::abs(a.left() - b.left()) <= by && std::abs(a.top() - b.top()) <= by
         && std::abs(a.right() - b.right()) <= by && std::abs(a.bottom() - b.bottom()) <= by;
}
}  // namespace

BOOST_AUTO_TEST_SUITE(PageFinderTestSuite)

BOOST_AUTO_TEST_CASE(charts_of_different_shapes) {
  const QList<QColor> colors{QColor(120, 80, 65),  QColor(200, 150, 130), QColor(90, 120, 155),  QColor(90, 110, 65),
                             QColor(130, 130, 175), QColor(100, 190, 170), QColor(215, 125, 45),  QColor(80, 90, 165),
                             QColor(195, 80, 95),   QColor(95, 60, 105),   QColor(160, 190, 65),  QColor(225, 160, 45),
                             QColor(55, 60, 150),   QColor(70, 150, 75),   QColor(175, 45, 60),   QColor(230, 200, 30),
                             QColor(190, 85, 150),  QColor(10, 135, 160),  QColor(243, 243, 242), QColor(200, 200, 200)};
  // columns, patch size, gap, tilt
  for (const auto& [columns, size, gap, tilt] :
       {std::tuple(5, 40, 8, 0), std::tuple(10, 26, 0, 0), std::tuple(1, 34, 3, 0), std::tuple(4, 44, 6, 4)}) {
    QImage image(blank(QColor(20, 20, 20)));
    QPainter painter(&image);
    painter.fillRect(40, 60, 520, 860, QColor(150, 125, 95));
    painter.translate(720, 90);
    painter.rotate(tilt);
    for (int i = 0; i < colors.size(); ++i) {
      painter.fillRect((i % columns) * (size + gap), (i / columns) * (size + gap), size, size, colors[i]);
    }
    painter.end();
    const QRect chart(BookPhoto::findColorChart(image));
    BOOST_CHECK_MESSAGE(chart.left() > 600 && chart.width() * chart.height() > 0, "columns " << columns);
    BOOST_CHECK(near(BookPhoto::findPage(image, chart), QRectF(40, 60, 520, 860), 6));
  }
}

BOOST_AUTO_TEST_CASE(colored_page_is_not_a_chart) {
  QImage image(blank(QColor(20, 20, 20)));
  QPainter painter(&image);
  painter.fillRect(100, 60, 600, 860, QColor(60, 140, 90));
  painter.fillRect(150, 120, 500, 80, QColor(200, 60, 50));
  painter.fillRect(300, 400, 200, 200, QColor(230, 220, 190));
  painter.end();
  BOOST_CHECK(BookPhoto::findColorChart(image).isNull());
  BOOST_CHECK(near(BookPhoto::findPage(image, QRect()), QRectF(100, 60, 600, 860), 6));
}

BOOST_AUTO_TEST_CASE(page_beside_colour_chart) {
  const QRect page(100, 80, 640, 840);
  const FilterData data(bookPhoto(page));
  BOOST_CHECK(near(PageFinder::findPageBox(NoStatus(), data, false, QSizeF(), 0.1), page, 6));
}

BOOST_AUTO_TEST_CASE(content_stays_inside_page_box) {
  const QRect page(100, 80, 640, 840);
  const FilterData data(bookPhoto(page));
  const QRectF content(ContentBoxFinder::findContentBox(NoStatus(), data, page));
  BOOST_REQUIRE(!content.isEmpty());
  BOOST_CHECK_LE(content.right(), page.right() + 1);
  BOOST_CHECK(near(content, QRectF(page.adjusted(80, 90, -80, -90)), 30));
}

BOOST_AUTO_TEST_CASE(white_scan_keeps_whole_image) {
  QImage image(blank(Qt::white));
  {
    QPainter painter(&image);
    drawLines(painter, QRect(150, 150, 900, 700));
  }
  const FilterData data(image);
  BOOST_CHECK(near(PageFinder::findPageBox(NoStatus(), data, false, QSizeF(), 0.1), image.rect(), 3));
}

BOOST_AUTO_TEST_CASE(printed_border_is_not_a_page_edge) {
  QImage image(blank(QColor(215, 200, 170)));
  {
    QPainter painter(&image);
    painter.setPen(QPen(Qt::black, 14));
    painter.drawRect(150, 150, 900, 700);
    drawLines(painter, QRect(250, 250, 700, 500));
  }
  const FilterData data(image);
  BOOST_CHECK(near(PageFinder::findPageBox(NoStatus(), data, false, QSizeF(), 0.1), image.rect(), 3));
}

BOOST_AUTO_TEST_SUITE_END()
}  // namespace Tests

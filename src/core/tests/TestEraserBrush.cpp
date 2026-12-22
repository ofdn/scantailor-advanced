// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include <BinaryImage.h>
#include <PolygonRasterizer.h>

#include <QImage>
#include <QPainterPath>
#include <boost/test/unit_test.hpp>

#include "filters/output/EraserBrush.h"
#include "filters/output/FillColorProperty.h"

using namespace output;
using namespace imageproc;

BOOST_AUTO_TEST_SUITE(EraserBrushTestSuite)

BOOST_AUTO_TEST_CASE(ring_keeps_its_middle) {
  QPainterPath stroke;
  stroke.addEllipse(QPointF(200, 200), 100, 100);
  BinaryImage page(400, 400, BLACK);
  PolygonRasterizer::fill(page, WHITE, EraserBrush::outline(stroke, 40), Qt::WindingFill);
  const QImage result(page.toQImage());
  BOOST_CHECK_EQUAL(qGray(result.pixel(300, 200)), 255);
  BOOST_CHECK_EQUAL(qGray(result.pixel(200, 100)), 255);
  BOOST_CHECK_EQUAL(qGray(result.pixel(200, 200)), 0);
  BOOST_CHECK_EQUAL(qGray(result.pixel(20, 20)), 0);
}

BOOST_AUTO_TEST_CASE(single_click_makes_a_dot) {
  const QRectF dot(EraserBrush::outline(QPainterPath(QPointF(50, 60)), 20).boundingRect());
  BOOST_CHECK_CLOSE(dot.width(), 20, 5);
  BOOST_CHECK_CLOSE(dot.center().x(), 50, 5);
}

BOOST_AUTO_TEST_CASE(paper_color_ignores_the_mark) {
  QImage page(400, 400, QImage::Format_RGB32);
  page.fill(QColor(150, 120, 90));
  for (int y = 180; y < 220; ++y) {
    for (int x = 150; x < 250; ++x) {
      page.setPixelColor(x, y, QColor(40, 40, 120));
    }
  }
  BOOST_CHECK(EraserBrush::paperColor(page, QRect(150, 180, 100, 40)) == QColor(150, 120, 90));
  BOOST_CHECK(EraserBrush::paperColor(page, QRect(900, 900, 10, 10)) == QColor(Qt::white));
}

BOOST_AUTO_TEST_CASE(picked_color_replaces_paper_color) {
  FillColorProperty fill;
  fill.setPaperColor(Qt::gray);
  BOOST_CHECK(fill.isPaperColor());
  fill.setColor(Qt::red);
  BOOST_CHECK(!fill.isPaperColor());
}

BOOST_AUTO_TEST_SUITE_END()

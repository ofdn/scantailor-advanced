// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include <filters/output/ColoredInkRemover.h>

#include <QImage>
#include <QPainter>
#include <boost/test/unit_test.hpp>

namespace Tests {
BOOST_AUTO_TEST_SUITE(ColoredInkRemoverTestSuite)

BOOST_AUTO_TEST_CASE(seal_goes_and_print_stays) {
  const QColor paper(210, 190, 155);
  const QColor print(45, 38, 30);
  QImage image(800, 600, QImage::Format_RGB32);
  image.fill(paper);
  {
    QPainter painter(&image);
    painter.fillRect(300, 200, 12, 200, QColor(85, 65, 150));
    painter.fillRect(500, 200, 12, 200, QColor(200, 30, 40));
    painter.fillRect(100, 290, 600, 12, print);
  }
  const QImage cleaned(output::removeColoredInk(image));

  BOOST_CHECK_GT(qGreen(cleaned.pixel(306, 230)), 170);
  BOOST_CHECK_GT(qGreen(cleaned.pixel(506, 230)), 170);
  BOOST_CHECK(cleaned.pixel(200, 296) == print.rgb());
  BOOST_CHECK(cleaned.pixel(306, 296) == print.rgb());
}

BOOST_AUTO_TEST_CASE(plain_page_is_unchanged) {
  QImage image(400, 400, QImage::Format_RGB32);
  image.fill(QColor(200, 175, 130));
  {
    QPainter painter(&image);
    painter.fillRect(50, 50, 300, 10, QColor(90, 72, 50));
  }
  BOOST_CHECK(output::removeColoredInk(image) == image);
}

BOOST_AUTO_TEST_SUITE_END()
}  // namespace Tests

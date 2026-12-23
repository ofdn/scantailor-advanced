// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include <BinaryImage.h>
#include <Dpi.h>
#include <filters/output/NonTextMarkRemover.h>

#include <QImage>
#include <QPainter>
#include <boost/test/unit_test.hpp>

using namespace imageproc;

namespace Tests {
BOOST_AUTO_TEST_SUITE(NonTextMarkRemoverTestSuite)

namespace {
bool isBlack(const QImage& image, const int x, const int y) {
  return qGray(image.pixel(x, y)) < 128;
}
}  // namespace

BOOST_AUTO_TEST_CASE(marks_go_and_print_stays) {
  QImage page(1600, 1600, QImage::Format_RGB32);
  page.fill(Qt::white);
  {
    QPainter painter(&page);
    painter.setBrush(Qt::black);
    painter.setPen(Qt::NoPen);
    for (int line = 0; line < 6; ++line) {
      for (int letter = 0; letter < 12; ++letter) {
        painter.drawRect(200 + letter * 60, 200 + line * 150, 45, 60);
      }
    }
    // full stop, zero after a space, exclamation mark after a space
    painter.drawEllipse(920, 245, 14, 14);
    painter.drawEllipse(975, 370, 30, 30);
    painter.drawRect(980, 500, 10, 40);
    painter.drawEllipse(978, 548, 14, 14);
    // dots in a row
    for (int i = 0; i < 8; ++i) {
      painter.drawEllipse(1100 + i * 30, 695, 12, 12);
    }
    // rule and frame
    painter.drawRect(500, 1150, 300, 6);
    painter.drawRect(60, 60, 6, 1480);
    // big and small holes, two of them close together
    painter.drawEllipse(1300, 900, 90, 95);
    painter.drawEllipse(1300, 300, 30, 28);
    painter.drawEllipse(600, 1300, 34, 34);
    painter.drawEllipse(400, 1400, 30, 30);
    painter.drawEllipse(440, 1412, 28, 30);
  }

  BinaryImage image(page);
  output::removeNonTextMarks(image, Dpi(600, 600));
  const QImage cleaned(image.toQImage());

  for (const QPoint& print : {QPoint(220, 220), QPoint(927, 252), QPoint(990, 385), QPoint(985, 520), QPoint(985, 555),
                              QPoint(1106, 701), QPoint(1316, 701), QPoint(600, 1153), QPoint(63, 1400)}) {
    BOOST_CHECK_MESSAGE(isBlack(cleaned, print.x(), print.y()), "lost " << print.x() << ", " << print.y());
  }
  for (const QPoint& hole :
       {QPoint(1345, 945), QPoint(1315, 314), QPoint(617, 1317), QPoint(415, 1415), QPoint(454, 1427)}) {
    BOOST_CHECK_MESSAGE(!isBlack(cleaned, hole.x(), hole.y()), "kept " << hole.x() << ", " << hole.y());
  }
}

BOOST_AUTO_TEST_SUITE_END()
}  // namespace Tests

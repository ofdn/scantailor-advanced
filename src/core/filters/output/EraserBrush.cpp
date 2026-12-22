// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "EraserBrush.h"

#include <QCoreApplication>
#include <QLineF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPathStroker>
#include <algorithm>
#include <cmath>
#include <vector>

#include "ImageViewBase.h"

namespace output {
EraserBrush::EraserBrush(ImageViewBase& view, const QImage& image, StrokeCallback strokeDone)
    : m_view(view), m_image(image), m_strokeDone(std::move(strokeDone)) {
  m_interaction.setInteractionStatusTip(
      QCoreApplication::translate("output::EraserBrush", "Release the mouse button to erase."));
}

void EraserBrush::setActive(bool active) {
  m_active = active;
  m_stroke = QPainterPath();
  m_interaction.release();
  m_view.update();
}

void EraserBrush::setSize(double size) {
  m_size = size;
  m_view.update();
}

QPointF EraserBrush::toImage(const QMouseEvent* event) const {
  return m_view.widgetToImage().map(event->pos() + QPointF(0.5, 0.5));
}

void EraserBrush::onMousePressEvent(QMouseEvent* event, InteractionState& interaction) {
  // Shift and the middle button still move the page
  if (!m_active || (event->button() != Qt::LeftButton) || (event->modifiers() & Qt::ShiftModifier)
      || interaction.captured()) {
    return;
  }
  interaction.capture(m_interaction);
  m_mousePos = toImage(event);
  m_stroke = QPainterPath(m_mousePos);
  m_view.update();
  event->accept();
}

void EraserBrush::onMouseMoveEvent(QMouseEvent* event, InteractionState& interaction) {
  if (!m_active) {
    return;
  }
  m_mousePos = toImage(event);
  m_view.update();
  if (interaction.capturedBy(m_interaction)) {
    if (QLineF(m_stroke.currentPosition(), m_mousePos).length() >= std::max(1.0, m_size / 8)) {
      m_stroke.lineTo(m_mousePos);
    }
    event->accept();
  }
}

void EraserBrush::onMouseReleaseEvent(QMouseEvent* event, InteractionState& interaction) {
  if (!interaction.capturedBy(m_interaction) || (event->button() != Qt::LeftButton)) {
    return;
  }
  m_stroke.lineTo(toImage(event));
  m_interaction.release();
  const QPolygonF area(outline(m_stroke, m_size));
  m_stroke = QPainterPath();
  if (area.boundingRect().intersects(m_image.rect())) {
    m_strokeDone(area, paperColor(m_image, area.boundingRect().toAlignedRect()));
  }
  m_view.update();
  event->accept();
}

void EraserBrush::draw(QPainter& painter) const {
  if (!m_active) {
    return;
  }
  painter.save();
  painter.setRenderHint(QPainter::Antialiasing);
  if (!m_stroke.isEmpty() || m_view.interactionState().capturedBy(m_interaction)) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(markColor());
    painter.drawPolygon(outline(m_stroke, m_size), Qt::WindingFill);
  }
  if (!m_view.underMouse()) {
    painter.restore();
    return;
  }
  // a dark ring inside a light one shows on both paper and ink
  painter.setBrush(Qt::NoBrush);
  for (const QPen& ring : {QPen(Qt::white, 3), QPen(Qt::black, 1.5)}) {
    QPen pen(ring);
    pen.setCosmetic(true);
    painter.setPen(pen);
    painter.drawEllipse(m_mousePos, m_size / 2, m_size / 2);
  }
  painter.restore();
}

QPolygonF EraserBrush::outline(const QPainterPath& stroke, double size) {
  QPainterPath shape;
  if (stroke.length() < 1) {
    shape.addEllipse(stroke.currentPosition(), size / 2, size / 2);
  } else {
    QPainterPathStroker stroker;
    stroker.setWidth(size);
    stroker.setCapStyle(Qt::RoundCap);
    stroker.setJoinStyle(Qt::RoundJoin);
    shape = stroker.createStroke(stroke);
  }
  return shape.toFillPolygon();
}

QColor EraserBrush::paperColor(const QImage& image, const QRect& area) {
  if (image.depth() == 1) {
    return Qt::white;
  }
  const int border = std::max(area.width(), area.height()) / 4 + 10;
  const QRect rect(area.adjusted(-border, -border, border, border).intersected(image.rect()));
  const int step = std::max(1, static_cast<int>(std::sqrt(rect.width() * double(rect.height()) / 20000)));

  std::vector<QRgb> pixels;
  for (int y = rect.top(); y <= rect.bottom(); y += step) {
    for (int x = rect.left(); x <= rect.right(); x += step) {
      pixels.push_back(image.pixel(x, y));
    }
  }
  if (pixels.empty()) {
    return Qt::white;
  }
  // the lighter part of the area is paper, the darker part is ink and marks
  std::sort(pixels.begin(), pixels.end(), [](QRgb a, QRgb b) { return qGray(a) < qGray(b); });
  const size_t from = pixels.size() * 6 / 10;
  const size_t to = std::max(from + 1, pixels.size() * 9 / 10);
  long red = 0, green = 0, blue = 0;
  for (size_t i = from; i < to; ++i) {
    red += qRed(pixels[i]);
    green += qGreen(pixels[i]);
    blue += qBlue(pixels[i]);
  }
  const long count = static_cast<long>(to - from);
  return QColor(red / count, green / count, blue / count);
}
}  // namespace output

// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#ifndef SCANTAILOR_OUTPUT_ERASERBRUSH_H_
#define SCANTAILOR_OUTPUT_ERASERBRUSH_H_

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPolygonF>
#include <functional>

#include "InteractionHandler.h"
#include "InteractionState.h"

class ImageViewBase;

namespace output {
/**
 * Paints over marks by hand. A finished stroke is handed over as its outline.
 */
class EraserBrush : public InteractionHandler {
 public:
  using StrokeCallback = std::function<void(const QPolygonF& outline, const QColor& color)>;

  EraserBrush(ImageViewBase& view, const QImage& image, StrokeCallback strokeDone);

  bool isActive() const { return m_active; }

  void setActive(bool active);

  /** Diameter in image pixels. */
  void setSize(double size);

  void draw(QPainter& painter) const;

  /** Marks what is erased. It is a color no book has. */
  static QColor markColor() { return QColor(255, 20, 200, 150); }

  static QPolygonF outline(const QPainterPath& stroke, double size);

  static QColor paperColor(const QImage& image, const QRect& area);

 protected:
  void onMousePressEvent(QMouseEvent* event, InteractionState& interaction) override;

  void onMouseMoveEvent(QMouseEvent* event, InteractionState& interaction) override;

  void onMouseReleaseEvent(QMouseEvent* event, InteractionState& interaction) override;

 private:
  QPointF toImage(const QMouseEvent* event) const;

  ImageViewBase& m_view;
  QImage m_image;
  StrokeCallback m_strokeDone;
  InteractionState::Captor m_interaction;
  QPainterPath m_stroke;
  QPointF m_mousePos;
  double m_size = 50;
  bool m_active = false;
};
}  // namespace output
#endif  // ifndef SCANTAILOR_OUTPUT_ERASERBRUSH_H_

// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "FillZoneEditor.h"

#include <QPainter>
#include <QPointer>
#include <QShortcut>
#include <boost/bind/bind.hpp>
#include <utility>

#include "ApplicationSettings.h"
#include "ImagePresentation.h"
#include "ImageTransformation.h"
#include "OutputMargins.h"
#include "Settings.h"
#include "Zone.h"
#include "ZoneContextMenuInteraction.h"
#include "ZoneSet.h"

namespace output {
class FillZoneEditor::MenuCustomizer {
 private:
  using StdMenuItems = ZoneContextMenuInteraction::StandardMenuItems;

 public:
  explicit MenuCustomizer(FillZoneEditor* editor) : m_editor(editor) {}

  std::vector<ZoneContextMenuItem> operator()(const EditableZoneSet::Zone& zone, const StdMenuItems& stdItems);

 private:
  FillZoneEditor* m_editor;
};


FillZoneEditor::FillZoneEditor(const QImage& image,
                               const ImagePixmapUnion& downscaledVersion,
                               const boost::function<QPointF(const QPointF&)>& origToImage,
                               const boost::function<QPointF(const QPointF&)>& imageToOrig,
                               const PageId& pageId,
                               std::shared_ptr<Settings> settings)
    : ZoneEditorBase(image, downscaledVersion, ImagePresentation(QTransform(), QRectF(image.rect())), OutputMargins()),
      m_brush(*this,
              image,
              [this](const QPolygonF& outline, const QColor& color) {
                PropertySet properties;
                properties.locateOrCreate<FillColorProperty>()->setPaperColor(color);
                zones().addZone(std::make_shared<EditableSpline>(SerializableSpline(outline)), properties);
                zones().commit();
              }),
      m_dragHandler(*this),
      m_zoomHandler(*this),
      m_colorAdapter(colorAdapterFor(image)),
      m_colorPickupInteraction(zones(), context()),
      m_origToImage(origToImage),
      m_imageToOrig(imageToOrig),
      m_pageId(pageId),
      m_settings(std::move(settings)) {
  zones().setDefaultProperties(m_settings->defaultFillZoneProperties());

  setMouseTracking(true);

  context().setContextMenuInteractionCreator(
      boost::bind(&FillZoneEditor::createContextMenuInteraction, this, boost::placeholders::_1));

  connect(&zones(), SIGNAL(committed()), SLOT(commitZones()));

  makeLastPreceeder(m_brush);

  rootInteractionHandler().makeLastFollower(*this);

  // We want these handlers after zone interaction handlers,
  // as some of those have their own drag and zoom handlers,
  // which need to get events before these standard ones.
  rootInteractionHandler().makeLastFollower(m_dragHandler);
  rootInteractionHandler().makeLastFollower(m_zoomHandler);

  for (const Zone& zone : m_settings->fillZonesForPage(pageId)) {
    auto spline = std::make_shared<EditableSpline>(zone.spline().transformed(m_origToImage));
    PropertySet properties(zone.properties());
    const auto fill = properties.locateOrCreate<FillColorProperty>();
    if (fill->isPaperColor()) {
      fill->setPaperColor(EraserBrush::paperColor(image, spline->toPolygon().boundingRect().toAlignedRect()));
    }
    zones().addZone(spline, properties);
    m_savedZones.push_back(spline);
  }

  setBrushSize(ApplicationSettings::getInstance().getEraserSize());
  setBrushEnabled(ApplicationSettings::getInstance().isEraserBrushEnabled());

  auto* undoShortcut = new QShortcut(QKeySequence::Undo, this);
  connect(undoShortcut, &QShortcut::activated, this, &FillZoneEditor::undoLast);
  auto* brushShortcut = new QShortcut(Qt::Key_B, this);
  connect(brushShortcut, &QShortcut::activated, this, [this]() { setBrushEnabled(true); });
  auto* smallerShortcut = new QShortcut(Qt::Key_BracketLeft, this);
  connect(smallerShortcut, &QShortcut::activated, this, [this]() { emit brushSizeStepped(-1); });
  auto* biggerShortcut = new QShortcut(Qt::Key_BracketRight, this);
  connect(biggerShortcut, &QShortcut::activated, this, [this]() { emit brushSizeStepped(1); });
}

FillZoneEditor::~FillZoneEditor() {
  m_settings->setDefaultFillZoneProperties(zones().defaultProperties());
}

void FillZoneEditor::onPaint(QPainter& painter, const InteractionState& interaction) {
  if (m_colorPickupInteraction.isActive(interaction)) {
    return;
  }

  painter.setRenderHint(QPainter::Antialiasing, false);

  painter.setPen(Qt::NoPen);

  painter.setCompositionMode(QPainter::CompositionMode_SourceOver);

  for (const EditableZoneSet::Zone& zone : zones()) {
    using FCP = FillColorProperty;
    const auto fill = zone.properties()->locateOrDefault<FCP>();
    painter.setBrush(fill->isPaperColor() ? EraserBrush::markColor() : m_colorAdapter(fill->color()));
    painter.drawPolygon(zone.spline()->toPolygon(), Qt::WindingFill);
  }
  m_brush.draw(painter);
}

void FillZoneEditor::setBrushEnabled(bool enabled) {
  if (enabled ? m_brush.isActive() : (m_shapes != nullptr)) {
    return;
  }
  // it's a member, so the list of shape handlers must not delete it
  m_colorPickupInteraction.stop();
  m_shapes.reset();
  if (!enabled) {
    m_shapes = std::make_unique<InteractionHandler>();
    m_shapes->makeLastFollower(*context().createDefaultInteraction());
    makeLastFollower(*m_shapes);
  }
  m_brush.setActive(enabled);
  emit brushEnabledChanged(enabled);
}

void FillZoneEditor::setBrushSize(int mm) {
  m_brush.setSize(mm / 25.4 * m_settings->getParams(m_pageId).outputDpi().horizontal());
}

void FillZoneEditor::undoLast() {
  if (zones().begin() == zones().end()) {
    return;
  }
  auto last = zones().end();
  --last;
  zones().removeZone(last->spline());
  zones().commit();
  update();
}

void FillZoneEditor::removeAll() {
  while (zones().begin() != zones().end()) {
    zones().removeZone(zones().begin()->spline());
  }
  zones().commit();
  update();
}

void FillZoneEditor::zoneModePicked() {
  setBrushEnabled(false);
}

InteractionHandler* FillZoneEditor::createContextMenuInteraction(InteractionState& interaction) {
  // Return a standard ZoneContextMenuInteraction but with a customized menu.
  return ZoneContextMenuInteraction::create(context(), interaction, MenuCustomizer(this));
}

InteractionHandler* FillZoneEditor::createColorPickupInteraction(const EditableZoneSet::Zone& zone,
                                                                 InteractionState& interaction) {
  m_colorPickupInteraction.startInteraction(zone, interaction);
  return &m_colorPickupInteraction;
}

void FillZoneEditor::commitZones() {
  ZoneSet zones;

  for (const EditableZoneSet::Zone& zone : this->zones()) {
    const SerializableSpline spline = SerializableSpline(*zone.spline()).transformed(m_imageToOrig);
    zones.add(Zone(spline, *zone.properties()));
  }

  m_settings->setFillZones(m_pageId, zones);

  emit invalidateThumbnail(m_pageId);

  // the image already has the saved zones painted in, so it must be made again without the removed ones
  for (const EditableSpline::Ptr& saved : m_savedZones) {
    if (!this->zones().propertiesFor(saved)) {
      m_savedZones.clear();
      emit savedZoneRemoved();
      break;
    }
  }
}

void FillZoneEditor::updateRequested() {
  update();
}

QColor FillZoneEditor::toOpaque(const QColor& color) {
  QColor adapted(color);
  adapted.setAlpha(0xff);
  return adapted;
}

QColor FillZoneEditor::toGrayscale(const QColor& color) {
  const int gray = qGray(color.rgb());
  return QColor(gray, gray, gray);
}

QColor FillZoneEditor::toBlackWhite(const QColor& color) {
  const int gray = qGray(color.rgb());
  return gray < 128 ? Qt::black : Qt::white;
}

FillZoneEditor::ColorAdapter FillZoneEditor::colorAdapterFor(const QImage& image) {
  switch (image.format()) {
    case QImage::Format_Mono:
    case QImage::Format_MonoLSB:
      return &FillZoneEditor::toBlackWhite;
    case QImage::Format_Indexed8:
      if (image.allGray()) {
        return &FillZoneEditor::toGrayscale;
      }
      // fall through
    default:
      return &FillZoneEditor::toOpaque;
  }
}

/*=========================== MenuCustomizer =========================*/

std::vector<ZoneContextMenuItem> FillZoneEditor::MenuCustomizer::operator()(const EditableZoneSet::Zone& zone,
                                                                            const StdMenuItems& stdItems) {
  std::vector<ZoneContextMenuItem> items;
  items.reserve(2);
  items.emplace_back(tr("Pick color"), boost::bind(&FillZoneEditor::createColorPickupInteraction, m_editor, zone,
                                                   boost::placeholders::_1));
  items.push_back(stdItems.deleteItem);
  return items;
}
}  // namespace output

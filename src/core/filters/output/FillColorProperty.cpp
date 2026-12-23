// Copyright (C) 2019  Joseph Artsimovich <joseph.artsimovich@gmail.com>, 4lex4 <4lex49@zoho.com>
// Use of this source code is governed by the GNU GPLv3 license that can be found in the LICENSE file.

#include "FillColorProperty.h"

#include <QDomDocument>

#include "PropertyFactory.h"

namespace output {
const char FillColorProperty::m_propertyName[] = "FillColorProperty";

FillColorProperty::FillColorProperty(const QDomElement& el)
    : m_rgb(rgbFromString(el.attribute("color"))), m_paperColor(el.attribute("paper") == "1") {}

void FillColorProperty::registerIn(PropertyFactory& factory) {
  factory.registerProperty(m_propertyName, &FillColorProperty::construct);
}

std::shared_ptr<Property> FillColorProperty::clone() const {
  return std::make_shared<FillColorProperty>(*this);
}

QDomElement FillColorProperty::toXml(QDomDocument& doc, const QString& name) const {
  QDomElement el(doc.createElement(name));
  el.setAttribute("type", m_propertyName);
  el.setAttribute("color", rgbToString(m_rgb));
  if (m_paperColor) {
    el.setAttribute("paper", "1");
  }
  return el;
}

std::shared_ptr<Property> FillColorProperty::construct(const QDomElement& el) {
  return std::make_shared<FillColorProperty>(el);
}

QRgb FillColorProperty::rgbFromString(const QString& str) {
  return QColor(str).rgb();
}

QString FillColorProperty::rgbToString(QRgb rgb) {
  return QColor(rgb).name();
}

FillColorProperty::FillColorProperty(const QColor& color) : m_rgb(color.rgb()) {}

QColor FillColorProperty::color() const {
  return QColor(m_rgb);
}

void FillColorProperty::setColor(const QColor& color) {
  m_rgb = color.rgb();
  m_paperColor = false;
}

void FillColorProperty::setPaperColor(const QColor& shownColor) {
  m_rgb = shownColor.rgb();
  m_paperColor = true;
}
}  // namespace output
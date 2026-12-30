#include "backend.h"
#include <algorithm>

QRectF Backend::boundsOfSelection() const {
  QRectF r;
  for (auto &c : doc.cards)
    if (selection.contains(c.id))
      r |= c.box;
  for (int i : marks)
    r |= doc.lines.at(i).bounds();
  return r;
}
QVariantMap Backend::info() const {
  auto r = boundsOfSelection();
  QRectF screen(boundingRect().center() + (r.topLeft() - doc.center) * doc.zoom,
                r.size() * doc.zoom);
  QVariantMap v{
      {"box", screen},
      {"active", selected() && mode == 0 && drag == None &&
                     animation.state() != QAbstractAnimation::Running},
      {"images", selection.size()},
      {"marks", marks.size()},
      {"text", false},
      {"stroke", false},
      {"ink", -1},
      {"font", "Inter"},
      {"size", 24.},
      {"width", 3.},
      {"bold", false},
      {"border", false}};
  bool first = true;
  for (int i : marks) {
    auto &s = doc.lines.at(i);
    if (first)
      v["ink"] = s.ink;
    else if (v["ink"].toInt() != s.ink)
      v["ink"] = -1;
    first = false;
    if (s.isText()) {
      v["text"] = true;
      v["font"] = s.font;
      v["size"] = s.width;
      v["bold"] = s.bold;
      v["border"] = s.border;
    } else {
      v["stroke"] = true;
      v["width"] = s.width;
    }
  }
  return v;
}
void Backend::edit(bool cap) {
  if (typing() || busy || drag != None)
    return;
  if (cap && single()) {
    for (auto &c : doc.cards)
      if (selection.contains(c.id)) {
        emit captionRequested(c.caption);
        return;
      }
  }
  if (marks.size() != 1 || !doc.lines.at(*marks.begin()).isText())
    return;
  prior = doc;
  editing = *marks.begin();
  selection.clear();
  auto &s = doc.lines[editing];
  if (!s.frame.isValid())
    s.frame = s.bounds().size() + QSizeF(s.width, s.width);
  emit changed();
  emit beginText(s.text);
}
void Backend::caption(QString value) {
  Board old = doc;
  for (auto &c : doc.cards)
    if (selection.contains(c.id))
      c.caption = value;
  commit(old);
}
void Backend::endText(QString value, bool cancel) {
  if (!typing())
    return;
  if (cancel || value.trimmed().isEmpty()) {
    doc = prior;
    marks.clear();
  } else
    updateText(value);
  editing = -1;
  if (!cancel && !value.trimmed().isEmpty() && lookbook())
    reflow();
  commit(prior);
  prior = {};
}
void Backend::style(QString key, QVariant value) {
  if (busy || drag != None)
    return;
  auto old = doc;
  for (int i : marks) {
    auto &s = doc.lines[i];
    if (key == "ink") {
      s.ink = qBound(0, value.toInt(), 7);
      doc.mask |= 1 << s.ink;
    }
    if (key == "width" && !s.isText())
      s.width = qMax(.01, value.toDouble());
    if (!s.isText())
      continue;
    if (key == "font")
      s.font = value.toString();
    if (key == "size")
      s.width = qMax(.1, value.toDouble());
    if (key == "bold")
      s.bold = value.toBool();
    if (key == "border")
      s.border = value.toBool();
  }
  if (typing()) {
    scheduleBackup();
    emit changed();
  } else {
    if (lookbook() && (key == "font" || key == "size" || key == "bold"))
      reflow();
    commit(old);
  }
}
void Backend::transformSelection(QPointF delta, double ratio) {
  auto map = [&](QPointF p) {
    return initial.topLeft() + (p - initial.topLeft()) * ratio + delta;
  };
  for (int i = 0; i < count(); i++)
    if (selection.contains(before.cards.at(i).id)) {
      auto box = before.cards.at(i).box;
      doc.cards[i].box = {map(box.topLeft()), box.size() * ratio};
    }
  // An explicitly selected annotation can also belong to a selected image.
  for (int i = 0; i < before.lines.size(); i++) {
    const auto &src = before.lines.at(i);
    if (!marks.contains(i) && !selection.contains(src.anchor))
      continue;
    auto &s = doc.lines[i];
    s = src;
    for (auto &p : s.points)
      p = map(p);
    s.width *= ratio;
    if (s.frame.isValid())
      s.frame *= ratio;
  }
}
void Backend::extra(QString a) {
  if (!selected())
    return;
  if (a == "duplicate") {
    Board old = doc;
    QMap<int, int> ids;
    int id = 0;
    QPointF d = QPointF(26, 26) / doc.zoom;
    for (auto &c : old.cards)
      id = qMax(id, c.id);
    for (auto c : old.cards)
      if (selection.contains(c.id)) {
        ids[c.id] = ++id;
        c.id = id;
        c.box.translate(d);
        doc.cards << c;
        if (lookbook())
          doc.manual[id] = c.box;
      }
    QSet<int> next;
    for (int i = 0; i < old.lines.size(); i++) {
      auto s = old.lines[i];
      if (!marks.contains(i) && !ids.contains(s.anchor))
        continue;
      s.anchor = ids.value(s.anchor, s.anchor);
      s.points.translate(d);
      if (marks.contains(i))
        next.insert(doc.lines.size());
      doc.lines << s;
    }
    marks = next;
    selection.clear();
    for (int n : ids)
      selection.insert(n);
  } else if (a == "front" || a == "back") {
    bool back = a == "back";
    std::stable_partition(
        doc.cards.begin(), doc.cards.end(),
        [&](const Card &c) { return selection.contains(c.id) == back; });
    QList<Stroke> lines;
    QSet<int> next;
    for (bool chosen : {back, !back})
      for (int i = 0; i < doc.lines.size(); i++)
        if (marks.contains(i) == chosen) {
          if (chosen)
            next.insert(lines.size());
          lines << doc.lines.at(i);
        }
    doc.lines = lines;
    marks = next;
  } else if (a == "flip") {
    for (auto &c : doc.cards)
      if (selection.contains(c.id)) {
        c.flipped = !c.flipped;
        for (auto &s : doc.lines)
          if (s.anchor == c.id) {
            double dx = s.isText() ? s.bounds().width() : 0;
            for (auto &p : s.points)
              p.setX(2 * c.box.center().x() - p.x() - dx);
          }
      }
  } else {
    auto all = boundsOfSelection();
    auto delta = [&](QRectF r) {
      if (a == "left")
        return QPointF(all.left() - r.left(), 0);
      if (a == "right")
        return QPointF(all.right() - r.right(), 0);
      if (a == "top")
        return QPointF(0, all.top() - r.top());
      return QPointF(0, all.bottom() - r.bottom());
    };
    for (auto &c : doc.cards)
      if (selection.contains(c.id))
        doc.transform(c, c.box.translated(delta(c.box)));
    for (int i : marks) {
      auto &s = doc.lines[i];
      if (!selection.contains(s.anchor))
        s.points.translate(delta(s.bounds()));
    }
  }
}

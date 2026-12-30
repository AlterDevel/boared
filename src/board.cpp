#include "board.h"
#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <cmath>

QRectF Board::bounds() const {
  QRectF b;
  for (auto &c : cards)
    b |= c.box;
  for (auto &s : lines)
    b |= s.bounds();
  return b;
}
void Board::place(const QList<QImage> &images, QPointF at) {
  int id = 0;
  for (auto &c : cards)
    id = qMax(id, c.id);
  int cols = std::ceil(std::sqrt(images.size() * 1.35));
  cols = qMin(cols, int(images.size()));
  for (int i = 0; i < images.size(); ++i) {
    const auto &im = images[i];
    QRectF r({}, QSizeF(im.size()).scaled(360, 300, Qt::KeepAspectRatio));
    r.moveCenter(at +
                 QPointF((i % cols - (cols - 1) * .5) * 380,
                         (i / cols - ((images.size() - 1) / cols) * .5) * 320));
    cards.append({++id, r, im});
  }
}
void Board::transform(Card &c, QRectF r) {
  double ratio = r.width() / c.box.width();
  for (auto &s : lines)
    if (s.anchor == c.id) {
      for (auto &p : s.points)
        p = r.topLeft() + (p - c.box.topLeft()) * ratio;
      s.width *= ratio;
      if (s.frame.isValid())
        s.frame *= ratio;
    }
  c.box = r;
}
void Board::restore() {
  if (manual.isEmpty())
    return;
  for (auto &c : cards)
    if (manual.contains(c.id))
      transform(c, manual.value(c.id));
  for (auto &s : lines)
    if (s.manualBox.isValid()) {
      double factor = s.manualBox.width() / s.bounds().width();
      s.points[0] = s.manualBox.topLeft();
      s.width *= factor;
      if (s.frame.isValid())
        s.frame *= factor;
      s.manualBox = {};
    }
  manual.clear();
  center = oldCenter;
  zoom = oldZoom;
}
void Board::arrange() {
  if (!manual.isEmpty())
    return;
  oldCenter = center;
  oldZoom = zoom;
  QRectF extent;
  QList<Card *> order;
  for (auto &c : cards) {
    manual[c.id] = c.box;
    order << &c;
    extent |= c.box;
  }
  // Temporary layout rectangles let text participate without rasterizing it.
  QList<Card> textBoxes;
  for (int i = 0; i < lines.size(); ++i) {
    auto &s = lines[i];
    if (!s.isText())
      continue;
    s.anchor = 0;
    auto r = s.bounds();
    if (r.isEmpty())
      continue;
    if (!s.manualBox.isValid())
      s.manualBox = r;
    textBoxes.append({-i - 1, r, {}});
    extent |= r;
  }
  for (auto &c : textBoxes)
    order << &c;
  if (order.empty())
    return;
  if (!textBoxes.empty())
    manual[0] = {};
  // Keep a full-height edge image beside its neighbors instead of folding it
  // into one of the smaller rows.
  Card *lead = nullptr;
  bool left = false;
  if (order.size() >= 3) {
    for (auto c : order) {
      if (c->box.height() < .85 * extent.height())
        continue;
      QRectF rest;
      double tallest = 0;
      for (auto other : order)
        if (c != other) {
          rest |= other->box;
          tallest = qMax(tallest, other->box.height());
        }
      if (tallest > .8 * c->box.height())
        continue;
      left = c->box.right() <= rest.left();
      if (left || c->box.left() >= rest.right()) {
        lead = c;
        break;
      }
    }
    if (lead)
      order.removeOne(lead);
  }
  // Cluster by vertical overlap, then justify each row in the user's reading
  // order.
  std::stable_sort(order.begin(), order.end(), [](auto a, auto b) {
    return a->box.center().y() < b->box.center().y();
  });
  QList<QList<Card *>> rows;
  for (auto c : order) {
    if (rows.empty() ||
        c->box.center().y() - rows.last().first()->box.center().y() >
            .48 * (c->box.height() + rows.last().first()->box.height()) * .5)
      rows.append(QList<Card *>{});
    rows.last() << c;
  }
  double w = 0;
  for (auto &row : rows) {
    std::stable_sort(row.begin(), row.end(), [](auto a, auto b) {
      return a->box.center().x() < b->box.center().x();
    });
    double sum = 0;
    for (auto c : row)
      sum += c->box.width() + 14;
    w = qMax(w, sum - 14);
  }
  double y = 0;
  QMap<int, QRectF> boxes;
  for (auto &row : rows) {
    double ratio = 0, x = 0;
    for (auto c : row)
      ratio += c->box.width() / c->box.height();
    double h = (w - 14 * (row.size() - 1)) / ratio;
    for (auto c : row) {
      double cw = h * c->box.width() / c->box.height();
      boxes[c->id] = {x, y, cw, h};
      x += cw + 14;
    }
    y += h + 14;
  }
  if (lead) {
    double h = y - 14, cw = h * lead->box.width() / lead->box.height();
    if (left)
      for (auto &box : boxes)
        box.translate(cw + 14, 0);
    boxes[lead->id] = {left ? 0 : w + 14, 0, cw, h};
    w += cw + 14;
  }
  auto offset = extent.center() - QPointF(w / 2, (y - 14) / 2);
  for (auto &c : cards)
    transform(c, boxes[c.id].translated(offset));
  for (auto &c : textBoxes) {
    auto &s = lines[-c.id - 1];
    auto r = boxes[c.id].translated(offset);
    s.points[0] = r.topLeft();
    double scale = r.width() / c.box.width();
    s.width *= scale;
    if (s.frame.isValid())
      s.frame *= scale;
  }
}
QString Board::images(const QStringList &paths, QList<QImage> &out,
                      QList<Source> *sources) {
  for (const auto &path : paths) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
      return f.errorString();
    auto bytes = f.readAll();
    QBuffer input(&bytes);
    input.open(QIODevice::ReadOnly);
    QImageReader reader(&input);
    reader.setAutoTransform(true);
    auto image = reader.read();
    if (image.isNull())
      return path + " — " + reader.errorString();
    out.append(image);
    if (sources)
      sources->append({QFileInfo(path).fileName(), bytes});
  }
  return {};
}
QString Board::save(const QString &path, bool recovery) const {
  if (recovery && QFileInfo::exists(path)) {
    QFile previous(path);
    if (!previous.open(QIODevice::ReadOnly) ||
        !previous.read(64).startsWith("{\"autosave\":true,"))
      return QObject::tr("Autosave filename already in use");
  }
  QJsonArray photos, marks;
  for (const auto &c : cards) {
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    if (!c.image.save(&buf, "PNG"))
      return QObject::tr("Image encoding failed");
    photos.append(QJsonArray{
        c.id, c.box.x(), c.box.y(), c.box.width(),
        QString::fromLatin1(bytes.toBase64()), c.caption, c.source.name,
        QString::fromLatin1(c.source.bytes.toBase64()),
        manual.contains(c.id)
            ? QJsonArray{manual[c.id].x(), manual[c.id].y(),
                         manual[c.id].width(), manual[c.id].height()}
            : QJsonArray{},
        c.flipped});
  }
  for (const auto &s : lines) {
    QJsonArray a{s.ink, s.anchor, s.width};
    for (auto p : s.points) {
      a.append(p.x());
      a.append(p.y());
    }
    a.append(QJsonArray{s.text, s.font, s.bold, s.frame.width(),
                        s.frame.height(), s.border, s.manualBox.x(),
                        s.manualBox.y(), s.manualBox.width(),
                        s.manualBox.height(), s.spans});
    marks.append(a);
  }
  QSaveFile f(path);
  f.setDirectWriteFallback(false);
  if (!f.open(QIODevice::WriteOnly))
    return f.errorString();
  auto data =
      QJsonDocument(
          QJsonObject{
              {"autosave", recovery},
              {"boared", 2},
              {"manualView", QJsonArray{oldCenter.x(), oldCenter.y(), oldZoom}},
              {"images", photos},
              {"strokes", marks},
              {"visible", show},
              {"mask", mask},
              {"view", QJsonArray{center.x(), center.y(), zoom}}})
          .toJson(QJsonDocument::Compact);
  if (f.write(data) != data.size() || !f.commit())
    return f.errorString();
  return {};
}
QString Board::load(const QString &path, Board &result) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
    return f.errorString();
  auto obj = QJsonDocument::fromJson(f.readAll()).object();
  auto invalid = QObject::tr("Invalid Boared file");
  auto valid = [](QJsonValue v) {
    return v.isDouble() && std::abs(v.toDouble()) < 1e12;
  };
  Board b;
  auto v = obj["view"].toArray();
  b.center = {v.at(0).toDouble(), v.at(1).toDouble()};
  b.zoom = v.at(2).toDouble();
  b.mask = obj["mask"].toInt(-1);
  b.show = obj["visible"].toBool();
  auto mv = obj["manualView"].toArray();
  if (valid(mv.at(0)) && valid(mv.at(1)) && mv.at(2).toDouble() >= .00001 &&
      mv.at(2).toDouble() <= 128) {
    b.oldCenter = {mv.at(0).toDouble(), mv.at(1).toDouble()};
    b.oldZoom = mv.at(2).toDouble();
  }
  int version = obj["boared"].toInt();
  if (version == 1)
    b.mask |= 240;
  if ((version != 1 && version != 2) || !obj["images"].isArray() ||
      !obj["strokes"].isArray() || !obj["visible"].isBool() || b.mask < 0 ||
      b.mask > 255 || !valid(v.at(0)) || !valid(v.at(1)) || b.zoom < .00001 ||
      b.zoom > 128)
    return invalid;
  QSet<int> ids{0};
  for (auto value : obj["images"].toArray()) {
    auto a = value.toArray();
    int id = a.at(0).toInt(-1);
    double w = a.at(3).toDouble();
    if (id <= 0 || id > 100000000 || ids.contains(id) || !valid(a.at(1)) ||
        !valid(a.at(2)) || !valid(a.at(3)) || w <= 0)
      return invalid;
    auto im = QImage::fromData(
        QByteArray::fromBase64(a.at(4).toString().toLatin1()), "PNG");
    if (im.isNull())
      return invalid;
    ids.insert(id);
    b.cards.append({id,
                    {a.at(1).toDouble(), a.at(2).toDouble(), w,
                     w * im.height() / im.width()},
                    im,
                    a.at(5).toString(),
                    {a.at(6).toString(),
                     QByteArray::fromBase64(a.at(7).toString().toLatin1())}});
    b.cards.last().flipped = a.at(9).toBool();
    auto r = a.at(8).toArray();
    if (!r.empty()) {
      if (!valid(r.at(0)) || !valid(r.at(1)) || !valid(r.at(2)) ||
          !valid(r.at(3)) || r.at(2).toDouble() <= 0 || r.at(3).toDouble() <= 0)
        return invalid;
      b.manual[id] = {r.at(0).toDouble(), r.at(1).toDouble(),
                      r.at(2).toDouble(), r.at(3).toDouble()};
    }
  }
  for (auto value : obj["strokes"].toArray()) {
    auto a = value.toArray();
    Stroke s{a.at(0).toInt(-1), a.at(1).toInt(-1), a.at(2).toDouble(), {}};
    if (!a.empty() && a.last().isArray()) {
      auto style = a.last().toArray();
      a.removeLast();
      s.text = style.at(0).toString();
      s.font = style.at(1).toString();
      s.bold = style.at(2).toBool();
      if (style.at(3).toDouble() > 0 && style.at(4).toDouble() > 0) {
        if (!valid(style.at(3)) || !valid(style.at(4)))
          return invalid;
        s.frame = {style.at(3).toDouble(), style.at(4).toDouble()};
      }
      s.border = style.at(5).toBool();
      for (auto value : style.at(10).toArray()) {
        auto a = value.toArray();
        if (a.at(0).toInt(-1) >= 0 && a.at(1).toInt() > a.at(0).toInt() &&
            a.at(1).toInt() <= s.text.size() && a.at(2).isString())
          s.spans.append(a);
      }
      if (valid(style.at(6)) && valid(style.at(7)) && valid(style.at(8)) &&
          valid(style.at(9)) && style.at(8).toDouble() > 0 &&
          style.at(9).toDouble() > 0) {
        s.manualBox = {style.at(6).toDouble(), style.at(7).toDouble(),
                       style.at(8).toDouble(), style.at(9).toDouble()};
        b.manual[0] = {};
      }
    }
    if (s.ink < 0 || s.ink >= 8 || !ids.contains(s.anchor) || !valid(a.at(2)) ||
        s.width <= 0 || a.size() < 5 || a.size() % 2 == 0)
      return invalid;
    for (int i = 3; i < a.size(); i += 2) {
      if (!valid(a.at(i)) || !valid(a.at(i + 1)))
        return invalid;
      s.points << QPointF(a.at(i).toDouble(), a.at(i + 1).toDouble());
    }
    b.lines.append(s);
  }
  result = b;
  return {};
}

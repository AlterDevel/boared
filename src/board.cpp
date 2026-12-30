#include "board.h"
#include <QBuffer>
#include <QFile>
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
    b |= s.points.boundingRect().adjusted(-s.width, -s.width, s.width, s.width);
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
    }
  c.box = r;
}
// Justify each row without cropping. A tall lead image spans both rows in each
// spread.
void Board::arrange() {
  const double gap = 14;
  double y = 0;
  for (int start = 0; start < cards.size();) {
    int n = qMin(7, int(cards.size()) - start);
    if (cards.size() - start == 8)
      n = 5;
    auto aspect = [&](int i) {
      return double(cards[i].image.width()) / cards[i].image.height();
    };
    auto row = [&](int from, int end, double x, double top, double w,
                   bool draw) {
      double sum = 0;
      for (int i = from; i < end; i++)
        sum += aspect(i);
      double h = (w - gap * (end - from - 1)) / sum;
      if (draw)
        for (int i = from; i < end; i++) {
          transform(cards[i], {x, top, h * aspect(i), h});
          x += h * aspect(i) + gap;
        }
      return h;
    };
    int end = start + n;
    if (n < 3) {
      y += row(start, end, 0, y, 1200, true) + gap;
    } else {
      int lead = start;
      for (int i = start + 1; i < end; i++)
        if (aspect(i) < aspect(lead))
          lead = i;
      cards.swapItemsAt(start, lead);
      int mid = start + 1 + n / 2;
      double lo = 0, hi = 1200 - gap * (n + 1);
      for (int j = 0; j < 40; j++) {
        double w = (lo + hi) / 2, rest = 1200 - w - gap;
        if (w / aspect(start) < row(start + 1, mid, 0, 0, rest, false) + gap +
                                    row(mid, end, 0, 0, rest, false))
          lo = w;
        else
          hi = w;
      }
      double x = start % 2 ? 0 : lo + gap;
      transform(cards[start],
                {start % 2 ? 1200 - lo : 0, y, lo, lo / aspect(start)});
      y += row(start + 1, mid, x, y, 1200 - lo - gap, true) + gap;
      y += row(mid, end, x, y, 1200 - lo - gap, true) + gap;
    }
    start = end;
  }
}
QString Board::images(const QStringList &paths, QList<QImage> &out) {
  for (const auto &path : paths) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    auto image = reader.read();
    if (image.isNull())
      return path + " — " + reader.errorString();
    out.append(image);
  }
  return {};
}
QString Board::save(const QString &path) const {
  QJsonArray photos, marks;
  for (const auto &c : cards) {
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    if (!c.image.save(&buf, "PNG"))
      return QObject::tr("Image encoding failed");
    photos.append(QJsonArray{c.id, c.box.x(), c.box.y(), c.box.width(),
                             QString::fromLatin1(bytes.toBase64())});
  }
  for (const auto &s : lines) {
    QJsonArray a{s.ink, s.anchor, s.width};
    for (auto p : s.points) {
      a.append(p.x());
      a.append(p.y());
    }
    marks.append(a);
  }
  QSaveFile f(path);
  f.setDirectWriteFallback(false);
  if (!f.open(QIODevice::WriteOnly))
    return f.errorString();
  auto data =
      QJsonDocument(
          QJsonObject{{"boared", 1},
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
  if (obj["boared"].toInt() != 1 || !obj["images"].isArray() ||
      !obj["strokes"].isArray() || !obj["visible"].isBool() || b.mask < 0 ||
      b.mask > 15 || !valid(v.at(0)) || !valid(v.at(1)) || b.zoom < .00001 ||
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
                    im});
  }
  for (auto value : obj["strokes"].toArray()) {
    auto a = value.toArray();
    Stroke s{a.at(0).toInt(-1), a.at(1).toInt(-1), a.at(2).toDouble(), {}};
    if (s.ink < 0 || s.ink >= 4 || !ids.contains(s.anchor) || !valid(a.at(2)) ||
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

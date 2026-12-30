#pragma once
#include <QImage>
#include <QPolygonF>
#include <QStringList>

struct Card {
  int id;
  QRectF box;
  QImage image;
  bool operator==(const Card &c) const {
    return id == c.id && box == c.box && image.cacheKey() == c.image.cacheKey();
  }
};
struct Stroke {
  int ink, anchor;
  double width;
  QPolygonF points;
  bool operator==(const Stroke &s) const {
    return ink == s.ink && anchor == s.anchor && width == s.width &&
           points == s.points;
  }
};
struct Board {
  QList<Card> cards;
  QList<Stroke> lines;
  int mask = 15;
  bool show = true;
  QPointF center;
  double zoom = 1;
  bool operator==(const Board &b) const {
    return cards == b.cards && lines == b.lines && mask == b.mask &&
           show == b.show;
  }
  QRectF bounds() const;
  void place(const QList<QImage> &, QPointF);
  void transform(Card &, QRectF);
  void arrange();
  QString save(const QString &) const;
  static QString load(const QString &, Board &);
  static QString images(const QStringList &, QList<QImage> &);
};

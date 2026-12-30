#pragma once
#include <QImage>
#include <QJsonArray>
#include <QMap>
#include <QSet>
#include <QVariantList>
struct Source {
  QString name;
  QByteArray bytes;
};
#include <QPolygonF>
#include <QStringList>

struct Card {
  int id;
  QRectF box;
  QImage image;
  QString caption = {};
  Source source = {};
  bool flipped = false;
  bool operator==(const Card &c) const {
    return flipped == c.flipped && caption == c.caption && id == c.id &&
           box == c.box && image.cacheKey() == c.image.cacheKey();
  }
};
struct Stroke {
  int ink, anchor;
  double width;
  QPolygonF points;
  QString text = {}, font = {};
  bool bold = false;
  QSizeF frame = {};
  bool border = false;
  QRectF manualBox = {};
  QJsonArray spans = {};
  bool isText() const { return !text.isEmpty() || frame.isValid(); }
  QRectF bounds() const;
  void paint(QPainter *, QColor) const;
  bool touches(QPointF, double) const;
  bool operator==(const Stroke &s) const {
    return spans == s.spans && manualBox == s.manualBox && frame == s.frame &&
           border == s.border && text == s.text && font == s.font &&
           bold == s.bold && ink == s.ink && anchor == s.anchor &&
           width == s.width && points == s.points;
  }
};
struct Board {
  QList<Card> cards;
  QList<Stroke> lines;
  int mask = 255;
  QMap<int, QRectF> manual;
  QPointF oldCenter;
  double oldZoom = 1;
  void restore();
  QString output(QString, QString, bool, QVariantList, QColor, QColor) const;
  void render(QPainter *, const QVariantList &, QColor, QColor, bool, QRectF,
              QSet<int> selection = {}, int skip = -1) const;
  bool show = true;
  QPointF center;
  double zoom = 1;
  bool operator==(const Board &b) const {
    return manual == b.manual && cards == b.cards && lines == b.lines &&
           mask == b.mask && show == b.show;
  }
  QRectF bounds() const;
  void place(const QList<QImage> &, QPointF);
  void transform(Card &, QRectF);
  void arrange();
  QString save(const QString &, bool recovery = false) const;
  static QString load(const QString &, Board &);
  static QString images(const QStringList &, QList<QImage> &,
                        QList<Source> *sources = nullptr);
};

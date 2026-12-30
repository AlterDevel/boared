#include "board.h"
#include <QBuffer>
#include <QDir>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSaveFile>
#include <cmath>

static QFont face(const Stroke &s) {
  QFont f(s.font);
  f.setBold(s.bold);
  f.setPixelSize(100);
  return f;
}
static QRectF textArea(const Stroke &s) {
  return QFontMetricsF(face(s)).boundingRect(
      QRectF(0, 0, 100000, 100000), Qt::AlignLeft | Qt::AlignTop, s.text);
}
QRectF Stroke::bounds() const {
  if (!text.isEmpty())
    return QRectF(points.first(), textArea(*this).size() * (width / 100));
  return points.boundingRect().adjusted(-width, -width, width, width);
}
bool Stroke::touches(QPointF p, double margin) const {
  if (!text.isEmpty())
    return bounds().adjusted(-margin, -margin, margin, margin).contains(p);
  auto a = points.first();
  for (auto b : points) {
    auto v = b - a;
    double t =
        a == b
            ? 0
            : qBound(0.,
                     QPointF::dotProduct(p - a, v) / QPointF::dotProduct(v, v),
                     1.);
    if (QLineF(p, a + t * v).length() < margin + width / 2)
      return true;
    a = b;
  }
  return false;
}
void Stroke::paint(QPainter *p, QColor color) const {
  if (!text.isEmpty()) {
    p->save();
    p->translate(points.first());
    p->scale(width / 100, width / 100);
    p->setFont(face(*this));
    p->setPen(color);
    p->drawText(QRectF(0, 0, 100000, 100000), Qt::AlignLeft | Qt::AlignTop,
                text);
    p->restore();
    return;
  }
  p->setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  if (points.size() == 1)
    p->drawPoint(points.first());
  else
    p->drawPolyline(points);
}
void Board::render(QPainter *p, const QVariantList &colors, QColor fg,
                   QColor bg, bool captions, QRectF visible,
                   QSet<int> selection, int mark) const {
  p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform |
                    QPainter::TextAntialiasing);
  for (auto &c : cards) {
    if (!visible.intersects(c.box))
      continue;
    p->drawImage(c.box, c.image);
    if (captions && !c.caption.isEmpty()) {
      p->save();
      p->translate(c.box.bottomLeft());
      double scale = qMin(c.box.width() / 650, c.box.height() / 420);
      p->scale(scale, scale);
      double w = c.box.width() / scale;
      QFont f;
      f.setPixelSize(24);
      p->setFont(f);
      QRectF area(0, 0, w - 32, 100000);
      int flags = Qt::AlignLeft | Qt::TextWrapAnywhere | Qt::TextWordWrap;
      double h = p->boundingRect(area, flags, c.caption).height() + 24;
      double k = qMin(1., .45 * c.box.height() / scale / h);
      p->fillRect(QRectF(0, -h * k, w, h * k), bg);
      p->scale(k, k);
      p->setPen(fg);
      p->drawText(QRectF(16, -h + 12, w - 32, h), flags, c.caption);
      p->restore();
    }
    if (selection.contains(c.id)) {
      p->setPen(QPen(fg, 2 / zoom));
      p->drawRect(c.box);
      double d = 5 / zoom;
      p->fillRect(
          QRectF(c.box.bottomRight() - QPointF(d, d), QSizeF(2 * d, 2 * d)),
          fg);
    }
  }
  if (show)
    for (int i = 0; i < lines.size(); i++) {
      const auto &s = lines[i];
      if (!(mask & (1 << s.ink)))
        continue;
      s.paint(p, colors.value(s.ink, fg).value<QColor>());
      if (i == mark) {
        p->setPen(QPen(fg, 1.5 / zoom, Qt::DashLine));
        double d = 5 / zoom;
        p->drawRect(s.bounds().adjusted(-d, -d, d, d));
      }
    }
}
QString Board::output(QString path, QString type, bool captions,
                      QVariantList colors, QColor fg, QColor bg) const {
  auto failed = QObject::tr("Export failed");
  if (type == "sources") {
    QDir dir(path);
    if (!dir.exists() && !dir.mkpath("."))
      return failed;
    for (auto &c : cards) {
      QString name = QFileInfo(c.source.name).fileName();
      QByteArray bytes = c.source.bytes;
      if (bytes.isEmpty() || name.isEmpty() ||
          !name.contains(
              QRegularExpression("\\.(png|jpe?g|gif|webp|svg|bmp|tiff?|avif|"
                                 "heic|jxl|ico|ppm|pgm|pbm)$",
                                 QRegularExpression::CaseInsensitiveOption))) {
        name = QString("image-%1.png").arg(c.id);
        bytes.clear();
        QBuffer b(&bytes);
        b.open(QIODevice::WriteOnly);
        if (!c.image.save(&b, "PNG"))
          return failed;
      }
      QFile file;
      for (int n = 0;; n++) {
        file.setFileName(
            dir.filePath(n ? QString::number(n) + "-" + name : name));
        if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
          break;
        if (!file.exists())
          return file.errorString();
      }
      if (file.write(bytes) != bytes.size() || !file.flush()) {
        file.remove();
        return failed;
      }
    }
    return {};
  }
  QRectF r;
  for (auto &c : cards)
    r |= c.box;
  if (show)
    for (auto &s : lines)
      if (mask & (1 << s.ink))
        r |= s.bounds();
  if (r.isEmpty())
    return QObject::tr("Nothing visible to export");
  double pad = qMax(r.width(), r.height()) * .02;
  r.adjust(-pad, -pad, pad, pad);
  QSaveFile out(path);
  out.setDirectWriteFallback(false);
  if (!out.open(QIODevice::WriteOnly))
    return out.errorString();
  auto draw = [&](QPainter &p, double w, double h) {
    double k = qMin(w / r.width(), h / r.height());
    p.fillRect(QRectF(0, 0, w, h), bg);
    p.translate(w / 2, h / 2);
    p.scale(k, k);
    p.translate(-r.center());
    render(&p, colors, fg, bg, captions, r);
  };
  if (type == "pdf") {
    QPdfWriter pdf(&out);
    pdf.setResolution(300);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(r.width() > r.height() ? QPageLayout::Landscape
                                                  : QPageLayout::Portrait);
    QPainter p(&pdf);
    if (!p.isActive())
      return failed;
    draw(p, pdf.width(), pdf.height());
    if (!p.end())
      return failed;
  } else {
    double k = 4096 / qMax(r.width(), r.height());
    QImage im(qMax(1, int(std::ceil(r.width() * k))),
              qMax(1, int(std::ceil(r.height() * k))), QImage::Format_RGB32);
    if (im.isNull())
      return failed;
    QPainter p(&im);
    draw(p, im.width(), im.height());
    p.end();
    if (type == "png") {
      if (!im.save(&out, "PNG"))
        return failed;
    } else if (type == "html") {
      QByteArray bytes;
      QBuffer b(&bytes);
      b.open(QIODevice::WriteOnly);
      if (!im.save(&b, "PNG"))
        return failed;
      auto page = QByteArray("<!doctype html><meta charset=utf-8><meta "
                             "name=viewport content='width=device-width, "
                             "initial-scale=1'><title>Boared</"
                             "title><style>body{margin:0;background:") +
                  bg.name().toLatin1() +
                  "}img{display:block;width:100%;height:auto}</style><img "
                  "alt='Boared' src='data:image/png;base64," +
                  bytes.toBase64() + "'>";
      if (out.write(page) != page.size())
        return failed;
    } else
      return failed;
  }
  return out.commit() ? QString() : out.errorString();
}

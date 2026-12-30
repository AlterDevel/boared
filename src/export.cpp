#include "board.h"
#include <QBuffer>
#include <QDir>
#include <QPainter>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QSaveFile>
#include <cmath>

#include <QAbstractTextDocumentLayout>
#include <QCache>
#include <QJsonDocument>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
namespace {
class BoardText final : public QTextDocument {
  QVariant loadResource(int, const QUrl &) override { return {}; }
};
// Keep documents local to the paint or export thread. Scale a common
// typesetting size so zooming or exporting does not change Markdown line
// breaks.
QTextDocument *typeset(const Stroke &s) {
  thread_local QCache<QString, BoardText> cache(64);
  double width =
      s.frame.isValid() ? qMax(100., s.frame.width() * 100 / s.width - 40) : 0;
  QString key =
      s.font + ":" + QString::number(s.bold) + ":" +
      QString::number(width, 'f', 3) + ":" +
      QString::fromUtf8(QJsonDocument(s.spans).toJson(QJsonDocument::Compact)) +
      ":" + s.text;
  if (auto d = cache.object(key))
    return d;
  auto d = new BoardText;
  QFont font(s.font);
  font.setBold(s.bold);
  font.setPointSizeF(75);
  d->setDefaultFont(font);
  d->setDocumentMargin(0);
  d->setUseDesignMetrics(true);
  auto source = s.text;
  source.replace(QRegularExpression("(?<![ \\n])\\n(?!\\n)"), "  \n");
  d->setMarkdown(source, QTextDocument::MarkdownFeatures(
                             QTextDocument::MarkdownDialectGitHub) |
                             QTextDocument::MarkdownNoHTML);
  // Markdown drops list markers and delimiters. Match visible runs to the
  // source before applying any font overrides, without changing heading
  // weights.
  if (!s.spans.empty()) {
    struct Run {
      int start, length;
      QString font;
    };
    QList<Run> runs;
    int offset = 0;
    for (auto block = d->begin(); block.isValid(); block = block.next()) {
      for (auto it = block.begin(); !it.atEnd(); ++it) {
        auto fragment = it.fragment();
        auto str = fragment.text();
        if (str.isEmpty())
          continue;
        int pos = s.text.indexOf(str, offset);
        if (pos < 0)
          continue;
        offset = pos + str.size();
        for (auto item : s.spans) {
          auto a = item.toArray();
          int start = qMax(pos, a[0].toInt()), end = qMin(offset, a[1].toInt());
          if (end > start)
            runs.append({fragment.position() + start - pos, end - start,
                         a[2].toString()});
        }
      }
    }
    QTextCursor cursor(d);
    for (auto &r : runs) {
      cursor.setPosition(r.start);
      cursor.setPosition(r.start + r.length, QTextCursor::KeepAnchor);
      QTextCharFormat fmt;
      fmt.setFontFamilies({r.font});
      cursor.mergeCharFormat(fmt);
    }
  }
  d->setTextWidth(width ? width : -1);
  cache.insert(key, d);
  return d;
}
} // namespace
QRectF Stroke::bounds() const {
  if (isText()) {
    auto size = (typeset(*this)->size() + QSizeF(40, 32)) * (width / 100);
    return QRectF(points.first(), size.expandedTo(frame));
  }
  return points.boundingRect().adjusted(-width, -width, width, width);
}
bool Stroke::touches(QPointF p, double margin) const {
  if (isText())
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
  if (isText()) {
    p->save();
    p->translate(points.first());
    QRectF box({}, bounds().size());
    if (border) {
      p->setPen(QPen(color, width / 16));
      p->drawRect(box);
    }
    p->scale(width / 100, width / 100);
    p->translate(20, 15);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette.setColor(QPalette::Text, color);
    context.palette.setColor(QPalette::Link, color);
    typeset(*this)->documentLayout()->draw(p, context);
    p->restore();
    return;
  }
  QPainterPath path(points.first());
  for (int i = 1; i + 1 < points.size(); ++i)
    path.quadTo(points[i], (points[i] + points[i + 1]) * .5);
  path.lineTo(points.last());
  p->save();
  p->setBrush(Qt::NoBrush);
  for (auto layer :
       {std::pair{1.32, .12}, std::pair{1.1, .25}, std::pair{.94, .88}}) {
    auto shade = color;
    shade.setAlphaF(layer.second);
    p->setPen(QPen(shade, width * layer.first, Qt::SolidLine, Qt::RoundCap,
                   Qt::RoundJoin));
    if (points.size() == 1)
      p->drawPoint(points.first());
    else
      p->drawPath(path);
  }
  p->restore();
}
void Board::render(QPainter *p, const QVariantList &colors, QColor fg,
                   QColor bg, bool captions, QRectF visible, QSet<int>,
                   int skip) const {
  p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform |
                    QPainter::TextAntialiasing);
  for (auto &c : cards) {
    if (!visible.intersects(c.box))
      continue;
    p->save();
    if (c.flipped) {
      p->translate(c.box.center().x() * 2, 0);
      p->scale(-1, 1);
    }
    p->drawImage(c.box, c.image);
    p->restore();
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
  }
  if (show)
    for (int i = 0; i < lines.size(); i++) {
      const auto &s = lines[i];
      if (!(mask & (1 << s.ink)))
        continue;
      if (i != skip)
        s.paint(p, colors.value(s.ink, fg).value<QColor>());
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

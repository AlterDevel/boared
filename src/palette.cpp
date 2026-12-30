#include "backend.h"
#include <QClipboard>
#include <QColorSpace>
#include <QGuiApplication>
#include <QVector3D>
#include <cmath>

namespace {
double linear(double x) {
  return x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4);
}
QVector3D lab(QColor c) {
  double r = linear(c.redF()), g = linear(c.greenF()), b = linear(c.blueF());
  double l = std::cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b);
  double m = std::cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b);
  double s = std::cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
  return QVector3D(.2104542553 * l + .793617785 * m - .0040720468 * s,
                   1.9779984951 * l - 2.428592205 * m + .4505937099 * s,
                   .0259040371 * l + .7827717662 * m - .808675766 * s);
}
struct Sample {
  QColor rgb;
  QVector3D value;
  double weight = 0;
};
} // namespace
QVariantList Backend::palette(const QList<QImage> &images) {
  QMap<int, Sample> bins;
  for (auto image : images) {
    if (image.colorSpace().isValid() && image.colorSpace() != QColorSpace::SRgb)
      image.convertToColorSpace(QColorSpace::SRgb);
    QMap<int, Sample> local;
    double total = 0;
    int nx = qMin(128, image.width()), ny = qMin(128, image.height());
    for (int y = 0; y < ny; y++)
      for (int x = 0; x < nx; x++) {
        auto c = image.pixelColor(int((x + .5) * image.width() / nx),
                                  int((y + .5) * image.height() / ny));
        double opacity = c.alphaF();
        if (opacity < .05)
          continue;
        c.setAlpha(255);
        auto &v = local[c.rgb() & 0xf8f8f8];
        v.rgb = c;
        v.weight += opacity;
        total += opacity;
      }
    for (auto it = local.begin(); it != local.end(); ++it) {
      auto &v = bins[it.key()];
      v.rgb = it->rgb;
      v.weight += it->weight / total;
    }
  }
  if (bins.empty())
    return {};
  auto samples = bins.values();
  for (auto &s : samples)
    s.value = lab(s.rgb);
  QList<QVector3D> centers;
  auto nearest = [&](QVector3D v) {
    int idx = 0;
    for (int i = 1; i < centers.size(); i++)
      if ((v - centers[i]).lengthSquared() < (v - centers[idx]).lengthSquared())
        idx = i;
    return idx;
  };
  // Frequency controls the base tone. Distance and chroma keep smaller accents
  // in play.
  for (int i = 0; i < 6; i++) {
    double best = 0;
    QVector3D pick;
    for (auto &s : samples) {
      auto v = s.value;
      double d = i ? (v - centers[nearest(v)]).length() : 1;
      if (d < .085)
        continue;
      double score =
          i ? std::sqrt(s.weight) * d * (1 + 3 * std::hypot(v.y(), v.z()))
            : s.weight;
      if (score > best) {
        best = score;
        pick = v;
      }
    }
    if (best == 0)
      break;
    centers << pick;
  }
  for (int pass = 0; pass < 8; pass++) {
    QList<QVector3D> sum(centers.size());
    QList<double> weight(centers.size(), 0.);
    for (auto &s : samples) {
      int k = nearest(s.value);
      sum[k] += s.value * s.weight;
      weight[k] += s.weight;
    }
    for (int k = 0; k < centers.size(); k++)
      if (weight[k])
        centers[k] = sum[k] / weight[k];
    for (int i = centers.size() - 1; i > 0; i--)
      for (int j = 0; j < i; j++)
        if ((centers[i] - centers[j]).length() < .07) {
          centers.removeAt(i);
          break;
        }
  }
  // Use actual sampled colors rather than invented averages.
  QList<Sample> result(centers.size());
  for (auto &s : samples) {
    int k = nearest(s.value);
    auto &v = result[k];
    if (!v.weight ||
        (s.value - centers[k]).length() < (v.value - centers[k]).length()) {
      v.value = s.value;
      v.rgb = s.rgb;
    }
    v.weight += s.weight;
  }
  std::sort(result.begin(), result.end(),
            [](auto &a, auto &b) { return a.weight > b.weight; });
  double total = 0;
  for (auto &s : result)
    total += s.weight;
  QVariantList out;
  for (auto &s : result)
    if (s.weight) {
      auto c = s.rgb;
      double y = .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) +
                 .0722 * linear(c.blueF());
      out << QVariantMap{{"hex", c.name().toUpper()},
                         {"share", qRound(s.weight * 100 / total)},
                         {"darkText", y > .179}};
    }
  return out;
}
void Backend::extract() {
  if (typing() || busy || drag != None || selection.empty())
    return;
  QList<QImage> images;
  for (auto &c : doc.cards)
    if (selection.contains(c.id))
      images << c.image;
  auto result = std::make_shared<QVariantList>();
  job(
      [images, result] {
        *result = palette(images);
        return result->empty() ? tr("No visible colors") : QString();
      },
      [this, result] { emit paletteReady(*result); });
}
void Backend::copyColors(QString value) {
  QGuiApplication::clipboard()->setText(value);
  emit message(tr("Copied %1").arg(value));
}

#include <QPainter>
void Backend::insertPalette(QVariantList samples) {
  if (samples.empty() || busy || typing() || drag != None)
    return;
  int n = samples.size();
  QImage strip(216 * n + 48, 324, QImage::Format_RGB32);
  strip.fill(paper);
  QPainter p(&strip);
  p.setRenderHint(QPainter::TextAntialiasing);
  QFont font("Futura");
  font.setPixelSize(33);
  for (int i = 0; i < n; ++i) {
    auto data = samples[i].toMap();
    int x = 24 + i * 216;
    QString hex = data["hex"].toString();
    p.fillRect(x, 24, 216, 190, QColor(hex));
    p.setPen(foreground);
    p.setFont(font);
    p.drawText(QRect(x, 222, 216, 45), Qt::AlignCenter, hex);
    QFont small("Georgia");
    small.setPixelSize(23);
    small.setItalic(true);
    p.setFont(small);
    p.drawText(QRect(x, 266, 216, 34), Qt::AlignCenter,
               QString::number(data["share"].toInt()) + "%");
  }
  p.end();
  auto r = boundsOfSelection();
  QPointF pos = boundingRect().center();
  if (!r.isEmpty())
    pos += (QPointF(r.center().x(),
                    r.bottom() + 20 +
                        qMin(150., 180. * strip.height() / strip.width())) -
            doc.center) *
           doc.zoom;
  insert({strip}, pos);
  if (!lookbook())
    fit(doc.bounds());
}

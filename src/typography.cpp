#include "backend.h"
#include <QQuickTextDocument>
#include <QTextBlock>

namespace {
class FontPreview final : public QSyntaxHighlighter {
public:
  QJsonArray spans;
  using QSyntaxHighlighter::QSyntaxHighlighter;
  void highlightBlock(const QString &text) override {
    int offset = currentBlock().position();
    for (auto value : spans) {
      auto run = value.toArray();
      int first = qMax(0, run[0].toInt() - offset),
          last = qMin(int(text.size()), run[1].toInt() - offset);
      if (last <= first)
        continue;
      QTextCharFormat format;
      format.setFontFamilies({run[2].toString()});
      setFormat(first, last - first, format);
    }
  }
};
} // namespace
void Backend::watchEditor(QObject *obj) {
  if (!typing())
    return;
  auto quick = qobject_cast<QQuickTextDocument *>(obj);
  if (!quick)
    return;
  if (!highlighter)
    highlighter = new FontPreview(quick->textDocument());
  static_cast<FontPreview *>(highlighter.data())->spans =
      doc.lines.at(editing).spans;
  highlighter->rehighlight();
}
void Backend::updateText(QString value) {
  if (!typing())
    return;
  auto &s = doc.lines[editing];
  if (value == s.text)
    return;
  // Keep the ranges in source coordinates, including Markdown punctuation.
  int at = 0, oldEnd = s.text.size(), newEnd = value.size();
  while (at < oldEnd && at < newEnd && value[at] == s.text[at])
    ++at;
  while (oldEnd > at && newEnd > at &&
         value[newEnd - 1] == s.text[oldEnd - 1]) {
    --oldEnd;
    --newEnd;
  }
  QJsonArray result;
  for (auto v : s.spans) {
    auto a = v.toArray();
    int x = a[0].toInt(), y = a[1].toInt();
    if (x >= oldEnd)
      x += newEnd - oldEnd;
    else if (x > at)
      x = at;
    if (y > oldEnd)
      y += newEnd - oldEnd;
    else if (y > at)
      y = newEnd;
    if (x < y)
      result.append(QJsonArray{x, y, a[2].toString()});
  }
  s.text = value;
  s.spans = result;
  if (highlighter)
    static_cast<FontPreview *>(highlighter.data())->spans = result;
  scheduleBackup();
  emit changed();
}
void Backend::rangeFont(int from, int to, QString family) {
  if (!typing() || from >= to || from < 0 ||
      to > doc.lines[editing].text.size()) {
    style("font", family);
    return;
  }
  auto &s = doc.lines[editing];
  QJsonArray result;
  for (auto value : s.spans) {
    auto a = value.toArray();
    int x = a[0].toInt(), y = a[1].toInt();
    auto font = a[2].toString();
    if (x < from)
      result.append(QJsonArray{x, qMin(y, from), font});
    if (y > to)
      result.append(QJsonArray{qMax(x, to), y, font});
  }
  result.append(QJsonArray{from, to, family});
  s.spans = result;
  if (highlighter) {
    static_cast<FontPreview *>(highlighter.data())->spans = result;
    highlighter->rehighlight();
  }
  scheduleBackup();
  emit changed();
}

#pragma once
#include "board.h"
#include <QPointer>
#include <QQuickPaintedItem>
#include <QSet>
#include <QSyntaxHighlighter>
#include <QTimer>
#include <QVariantAnimation>
class FilePicker;
class Backend : public QQuickPaintedItem {
  Q_OBJECT
  Q_PROPERTY(bool autosave MEMBER autosave NOTIFY changed)
  Q_PROPERTY(QString recovery READ recovery NOTIFY changed)
  Q_PROPERTY(QString autoStatus MEMBER autoStatus NOTIFY changed)
  Q_PROPERTY(QStringList recent MEMBER recent NOTIFY changed)
  Q_PROPERTY(bool snapping MEMBER snapping NOTIFY changed)
  Q_PROPERTY(bool arrangeable READ arrangeable NOTIFY changed)
  Q_PROPERTY(bool lookbook READ lookbook NOTIFY changed)
  Q_PROPERTY(bool single READ single NOTIFY changed)
  Q_PROPERTY(QVariantMap info READ info NOTIFY changed)
  Q_PROPERTY(bool typing READ typing NOTIFY changed)
  Q_PROPERTY(QColor paper MEMBER paper NOTIFY paletteChanged)
  Q_PROPERTY(int count READ count NOTIFY changed)
  Q_PROPERTY(bool empty READ empty NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool busy MEMBER busy NOTIFY changed)
  Q_PROPERTY(QString name READ name NOTIFY changed)
  Q_PROPERTY(int mode MEMBER mode NOTIFY changed)
  Q_PROPERTY(int ink MEMBER ink NOTIFY changed)
  Q_PROPERTY(int mask READ mask NOTIFY changed)
  Q_PROPERTY(bool shown READ shown NOTIFY changed)
  Q_PROPERTY(double zoom READ zoom NOTIFY changed)
  Q_PROPERTY(bool selected READ selected NOTIFY changed)
  Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
  Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
  Q_PROPERTY(QColor accent MEMBER accent NOTIFY paletteChanged)
  Q_PROPERTY(QColor foreground MEMBER foreground NOTIFY paletteChanged)
  Q_PROPERTY(QVariantList colors MEMBER colors NOTIFY paletteChanged)
public:
  explicit Backend(FilePicker *picker = nullptr);
  int count() const { return doc.cards.size(); }
  bool empty() const { return !count() && doc.lines.empty(); }
  bool dirty() const { return !(doc == saved); }
  QString name() const;
  bool selected() const { return !marks.empty() || !selection.empty(); }
  bool single() const { return selection.size() == 1; }
  QString recovery() const;
  void scheduleBackup();
  Q_INVOKABLE void pauseBackup(bool paused);
  Q_INVOKABLE void watchEditor(QObject *);
  Q_INVOKABLE void updateText(QString);
  Q_INVOKABLE void rangeFont(int, int, QString);
  void preferences(QString file);
  void remember(QString file);
  bool arrangeable() const {
    if (count())
      return true;
    for (auto &s : doc.lines)
      if (s.isText())
        return true;
    return false;
  }
  Q_INVOKABLE void insertPalette(QVariantList samples);
  bool lookbook() const { return !doc.manual.isEmpty(); }
  Q_INVOKABLE void edit(bool caption = false);
  QVariantMap info() const;
  bool typing() const { return editing >= 0; }
  Q_INVOKABLE void extract();
  Q_INVOKABLE void copyColors(QString);
  static QVariantList palette(const QList<QImage> &);
  Q_INVOKABLE void style(QString, QVariant);
  Q_INVOKABLE void endText(QString, bool cancel = false);
  Q_INVOKABLE void caption(QString);
  QRectF boundsOfSelection() const;
  void extra(QString);
  void transformSelection(QPointF, double);

  Q_INVOKABLE void publish(QString type, bool layout, bool captions);
  int findMark(QPointF p) const;
  bool canUndo() const { return !past.empty(); }
  bool canRedo() const { return !future.empty(); }
  int mask() const { return doc.mask; }
  bool shown() const { return doc.show; }
  double zoom() const { return doc.zoom; }
  const Board &board() const { return doc; }
  Q_INVOKABLE void attach(QQuickItem *);
  Q_INVOKABLE void action(QString);
  Q_INVOKABLE void tool(int, int color = -1);
  Q_INVOKABLE void toggle(int);
  Q_INVOKABLE void drop(QList<QUrl>, QPointF);
  void load(QString);
  void insert(const QList<QImage> &, QPointF, QList<Source> sources = {});
  void paint(QPainter *) override;
signals:
  void newerBackup();
  void paletteReady(QVariantList colors);
  void beginText(QString value);
  void captionRequested(QString value);
  void changed();
  void paletteChanged();
  void message(QString text);

protected:
  bool eventFilter(QObject *, QEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void mouseDoubleClickEvent(QMouseEvent *) override;
  void wheelEvent(QWheelEvent *) override;
  void hoverMoveEvent(QHoverEvent *) override;
  void hoverLeaveEvent(QHoverEvent *) override;
  void mouseUngrabEvent() override;

private:
  QStringList recent;
  QPointer<QSyntaxHighlighter> highlighter;
  QTimer backupTimer;
  bool backupPaused = false;
  bool autosave = true, writing = false;
  QString autoStatus;
  void backup();
  QString settings;
  bool snapping = true;
  QList<QLineF> guides;
  QPointF snap(QRectF);
  QVariantAnimation animation;
  Board startLayout;
  void reflow(bool fitView = false);
  Board doc, saved, before;
  QList<Board> past, future;
  QSet<int> selection;
  FilePicker *picker;
  QString path, format;
  QColor paper;
  QSet<int> marks;
  int editing = -1;
  Board prior;
  QRectF initial;
  bool onlyMarks = false;
  bool layout = false, captions = false;
  QPointF textAt;
  bool adding = false, busy = false, space = false, hover = false;
  int mode = 0, ink = 0;
  QColor accent, foreground;
  QVariantList colors;
  QPointF pointer, start, origin, target;
  enum Drag { None, Pan, Move, Scale, Box, TextBox, Draw, Erase } drag = None;
  QPointF world(QPointF p) const {
    return doc.center + (p - boundingRect().center()) / doc.zoom;
  }
  int hit(QPointF) const;
  void press(QPointF, Qt::MouseButton, Qt::KeyboardModifiers,
             bool eraser = false);
  void move(QPointF);
  void finish();
  void fit(QRectF);
  void magnify(double, QPointF);
  void commit(const Board &);
  void read(QStringList, QPointF);
  void save(QString);
  void job(std::function<QString()> work, std::function<void()> done);
};

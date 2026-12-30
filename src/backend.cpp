#include "backend.h"
#include "portalfilepicker.h"
#include <QClipboard>
#include <QDir>
#include <QEventLoopLocker>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QMimeData>
#include <QPainter>
#include <QQuickWindow>
#include <QtConcurrentRun>
#include <cmath>

Backend::Backend(FilePicker *p) : picker(p ? p : new PortalFilePicker(this)) {
  setAcceptedMouseButtons(Qt::AllButtons);
  setAcceptHoverEvents(true);
  connect(this, &Backend::changed, this, [this] { update(); });
  connect(this, &Backend::paletteChanged, this, [this] { update(); });
  connect(picker, &FilePicker::failed, this, &Backend::message);
  connect(picker, &FilePicker::openSelected, this, [this](QList<QUrl> urls) {
    if (adding)
      drop(urls, target);
    else if (!urls.empty() && urls.first().isLocalFile())
      load(urls.first().toLocalFile());
    else
      emit message(tr("Choose a local file"));
  });
  connect(picker, &FilePicker::exportSelected, this, [this](QUrl url) {
    if (!url.isLocalFile())
      emit message(tr("Choose a local file"));
    else if (format.isEmpty())
      save(url.toLocalFile());
    else {
      auto type = format;
      format.clear();
      auto file = url.toLocalFile();
      if (type != "sources" &&
          !file.endsWith("." + type, Qt::CaseInsensitive)) {
        file += "." + type;
        if (QFileInfo::exists(file)) {
          emit message(tr("Choose a new filename"));
          return;
        }
      }
      job(
          [copy = doc, type, file, layout = layout, captions = captions,
           colors = colors, fg = foreground, bg = paper]() mutable {
            if (layout)
              copy.arrange();
            else
              copy.restore();
            return copy.output(file, type, captions, colors, fg, bg);
          },
          [this] { emit message(tr("Export complete")); });
    }
  });
}
QString Backend::name() const { return QFileInfo(path).completeBaseName(); }
void Backend::attach(QQuickItem *parent) {
  setParentItem(parent);
  auto resize = [this, parent] { setSize(parent->size()); };
  connect(parent, &QQuickItem::widthChanged, this, resize);
  connect(parent, &QQuickItem::heightChanged, this, resize);
  resize();
  if (parent->window())
    parent->window()->installEventFilter(this);
}
void Backend::job(std::function<QString()> work, std::function<void()> done) {
  if (busy)
    return;
  busy = true;
  emit changed();
  auto watcher = new QFutureWatcher<QString>(this);
  auto lock = std::make_shared<QEventLoopLocker>();
  connect(watcher, &QFutureWatcher<QString>::finished, this,
          [this, watcher, done, lock] {
            auto error = watcher->result();
            watcher->deleteLater();
            busy = false;
            if (error.isEmpty())
              done();
            else
              emit message(error);
            emit changed();
          });
  watcher->setFuture(QtConcurrent::run(std::move(work)));
}
void Backend::save(QString file) {
  if (!file.endsWith(".boared", Qt::CaseInsensitive)) {
    file += ".boared";
    if (QFileInfo::exists(file)) {
      emit message(tr("File exists. Choose the full .boared filename."));
      return;
    }
  }
  job([copy = doc, file] { return copy.save(file); },
      [this, file] {
        path = file;
        saved = doc;
        emit message(tr("Board saved"));
      });
}
void Backend::load(QString file) {
  auto b = std::make_shared<Board>();
  job([b, file] { return Board::load(file, *b); },
      [this, b, file] {
        doc = saved = *b;
        path = file;
        selection.clear();
        mark = -1;
        past.clear();
        future.clear();
        tool(0);
      });
}
void Backend::read(QStringList files, QPointF pos) {
  auto images = std::make_shared<QList<QImage>>();
  auto sources = std::make_shared<QList<Source>>();
  job([images, files,
       sources] { return Board::images(files, *images, sources.get()); },
      [this, images, pos, sources] { insert(*images, pos, *sources); });
}
void Backend::drop(QList<QUrl> urls, QPointF pos) {
  if (busy || drag != None)
    return;
  QStringList files;
  for (auto &u : urls) {
    if (!u.isLocalFile()) {
      emit message(tr("Choose a local file"));
      return;
    }
    files << u.toLocalFile();
  }
  if (!files.empty())
    read(files, pos);
}
void Backend::insert(const QList<QImage> &images, QPointF pos,
                     QList<Source> sources) {
  Board old = doc;
  doc.place(images, world(pos));
  for (int i = 0; i < sources.size(); i++)
    doc.cards[old.cards.size() + i].source = sources[i];
  selection.clear();
  mark = -1;
  for (int i = old.cards.size(); i < count(); i++)
    selection.insert(doc.cards[i].id);
  tool(0);
  if (images.size() > 1)
    fit(doc.bounds());
  commit(old);
}
void Backend::commit(const Board &old) {
  if (!(doc == old)) {
    past.append(old);
    if (past.size() > 80)
      past.removeFirst();
    future.clear();
  }
  emit changed();
}
void Backend::fit(QRectF r) {
  if (r.isEmpty()) {
    doc.center = {};
    doc.zoom = 1;
    return;
  }
  doc.center = r.center();
  doc.zoom = qBound(
      .00001, qMin((width() - 90) / r.width(), (height() - 110) / r.height()),
      8.);
}
void Backend::magnify(double by, QPointF p) {
  auto anchor = world(p);
  doc.zoom = qBound(.00001, doc.zoom * by, 128.);
  doc.center += anchor - world(p);
  emit changed();
}
void Backend::tool(int m, int color) {
  if (busy || drag != None)
    return;
  mode = m;
  mark = -1;
  if (color >= 0)
    ink = color;
  setCursor(mode == 1   ? Qt::CrossCursor
            : mode == 2 ? Qt::OpenHandCursor
            : mode == 3 ? Qt::PointingHandCursor
                        : Qt::ArrowCursor);
  emit changed();
}
void Backend::toggle(int i) {
  if (busy || drag != None)
    return;
  auto old = doc;
  if (i < 0)
    doc.show = !doc.show;
  else
    doc.mask ^= 1 << i;
  mark = -1;
  commit(old);
}
void Backend::action(QString a) {
  if (busy || drag != None)
    return;
  auto pos = hover ? pointer : boundingRect().center();
  auto old = doc;
  if (a == "new") {
    doc = saved = Board{};
    path.clear();
    selection.clear();
    mark = -1;
    past.clear();
    future.clear();
    tool(0);
    return;
  }
  if (a == "add" || a == "open") {
    format.clear();
    adding = a == "add";
    target = pos;
    picker->open(adding);
    return;
  }
  format.clear();
  if (a == "save" || a == "as") {
    if (path.isEmpty() || a == "as")
      picker->save(QUrl::fromLocalFile(
          path.isEmpty() ? QDir::homePath() + "/Untitled.boared" : path));
    else
      save(path);
    return;
  }
  if (a == "paste") {
    auto cb = QGuiApplication::clipboard();
    auto mime = cb->mimeData();
    if (mime && mime->hasUrls() && !mime->urls().empty() &&
        mime->urls().first().isLocalFile())
      drop(mime->urls(), pos);
    else if (auto im = cb->image(); !im.isNull())
      insert({im}, pos);
    else
      emit message(tr("Copy an image first"));
    return;
  }
  if (a == "undo" || a == "redo") {
    auto &from = a == "undo" ? past : future;
    auto &to = a == "undo" ? future : past;
    if (!from.empty()) {
      to << doc;
      doc = from.takeLast();
      selection.clear();
      mark = -1;
      emit changed();
    }
    return;
  }
  if (a == "fit" || a == "focus") {
    QRectF r;
    if (a == "focus")
      for (auto &c : doc.cards)
        if (selection.contains(c.id))
          r |= c.box;
    fit(r.isEmpty() ? doc.bounds() : r);
  } else if (a == "in" || a == "out" || a == "reset")
    magnify(a == "in"    ? 1.25
            : a == "out" ? .8
                         : 1 / doc.zoom,
            boundingRect().center());
  else if (a == "arrange" && count()) {
    if (lookbook())
      doc.restore();
    else {
      doc.arrange();
      fit(doc.bounds());
    }
    selection.clear();
    mark = -1;
  } else if (a == "all") {
    mark = -1;
    for (auto &c : doc.cards)
      selection.insert(c.id);
  } else if (a == "clear") {
    selection.clear();
    mark = -1;
    tool(0);
  } else if (a == "delete") {
    if (mark >= 0)
      doc.lines.removeAt(mark);
    for (int id : selection)
      doc.manual.remove(id);
    doc.cards.removeIf([&](const Card &c) { return selection.contains(c.id); });
    doc.lines.removeIf(
        [&](const Stroke &s) { return selection.contains(s.anchor); });
    selection.clear();
    mark = -1;
  }
  commit(old);
}
int Backend::hit(QPointF p) const {
  for (int i = count() - 1; i >= 0; i--)
    if (doc.cards[i].box.contains(p))
      return doc.cards[i].id;
  return 0;
}
void Backend::press(QPointF p, Qt::MouseButton button,
                    Qt::KeyboardModifiers mods, bool eraser) {
  if (busy || drag != None)
    return;
  before = doc;
  start = pointer = p;
  origin = world(p);
  int id = hit(origin);
  if (!eraser && (button != Qt::LeftButton || space || mode == 2)) {
    drag = Pan;
    return;
  }
  if (mode == 3 || eraser) {
    mark = -1;
    drag = Erase;
    move(p);
    return;
  }
  if (mode == 4) {
    textAt = origin;
    editing = -2;
    emit editor(1, "", ink, 24 / doc.zoom, "Sans Serif", false);
    return;
  }
  if (mode == 0) {
    mark = findMark(origin);
    if (mark >= 0) {
      selection.clear();
      drag = MoveMark;
      emit changed();
      return;
    }
  }
  if (mode == 1) {
    doc.show = true;
    doc.mask |= 1 << ink;
    drag = Draw;
    doc.lines.append({ink, id, 3. / doc.zoom, {origin}});
  } else {
    for (auto &c : doc.cards)
      if (selection.contains(c.id) &&
          QLineF(c.box.bottomRight(), origin).length() * doc.zoom < 13) {
        selection = {c.id};
        drag = Scale;
        emit changed();
        return;
      }
    if (id) {
      if (mods & Qt::ShiftModifier) {
        if (selection.contains(id))
          selection.remove(id);
        else
          selection.insert(id);
      } else if (!selection.contains(id))
        selection = {id};
      if (selection.contains(id))
        drag = Move;
    } else {
      selection.clear();
      mark = -1;
      drag = Box;
    }
  }
  emit changed();
}
void Backend::move(QPointF p) {
  pointer = p;
  auto point = world(p);
  if (drag == Pan)
    doc.center = before.center - (p - start) / doc.zoom;
  if (drag == Move || drag == Scale) {
    for (int i = 0; i < count(); i++) {
      auto &c = doc.cards[i];
      if (!selection.contains(c.id))
        continue;
      auto r = before.cards[i].box;
      if (drag == Move)
        r.translate(point - origin);
      else {
        double factor =
            QLineF(r.topLeft(), r.bottomRight() + point - origin).length() /
            QLineF(r.topLeft(), r.bottomRight()).length();
        r.setSize(r.size() * qBound(.02, factor, 100.));
      }
      doc.transform(c, r);
    }
  }
  if (drag == MoveMark)
    doc.lines[mark].points =
        before.lines[mark].points.translated(point - origin);
  if (drag == Box) {
    selection.clear();
    mark = -1;
    for (auto &c : doc.cards)
      if (QRectF(origin, point).normalized().intersects(c.box))
        selection.insert(c.id);
  }
  if (drag == Draw) {
    auto &points = doc.lines.last().points;
    if (QLineF(points.last(), point).length() * doc.zoom > .6)
      points << point;
  }
  if (drag == Erase && doc.show) {
    doc.lines.removeIf([&](const Stroke &s) {
      if (!(doc.mask & (1 << s.ink)))
        return false;
      return s.touches(point, 10 / doc.zoom);
    });
  }
  update();
}
void Backend::finish() {
  if (drag == None)
    return;
  drag = None;
  commit(before);
  before = {};
}
void Backend::mousePressEvent(QMouseEvent *e) {
  press(e->position(), e->button(), e->modifiers());
}
void Backend::mouseMoveEvent(QMouseEvent *e) { move(e->position()); }
void Backend::mouseReleaseEvent(QMouseEvent *e) {
  move(e->position());
  finish();
}
void Backend::mouseUngrabEvent() { finish(); }
void Backend::mouseDoubleClickEvent(QMouseEvent *e) {
  if (!busy && !mode && e->button() == Qt::LeftButton) {
    mark = findMark(world(e->position()));
    if (mark >= 0) {
      selection.clear();
      edit();
      return;
    }
    int id = hit(world(e->position()));
    selection.clear();
    mark = -1;
    if (id)
      selection.insert(id);
    action("focus");
  } else
    mousePressEvent(e);
}
void Backend::hoverMoveEvent(QHoverEvent *e) {
  hover = true;
  pointer = e->position();
}
void Backend::hoverLeaveEvent(QHoverEvent *) { hover = false; }
void Backend::wheelEvent(QWheelEvent *e) {
  if (busy || drag != None)
    return;
  if ((e->pointingDevice()->type() == QInputDevice::DeviceType::TouchPad ||
       (e->phase() != Qt::NoScrollPhase && !e->pixelDelta().isNull() &&
        e->source() == Qt::MouseEventSynthesizedBySystem)) &&
      !(e->modifiers() & Qt::ControlModifier)) {
    doc.center -=
        QPointF(e->pixelDelta().isNull() ? e->angleDelta() : e->pixelDelta()) /
        doc.zoom;
    update();
  } else
    magnify(std::pow(1.0016, e->angleDelta().y() ? e->angleDelta().y()
                                                 : e->pixelDelta().y()),
            e->position());
}
bool Backend::eventFilter(QObject *, QEvent *e) {
  auto type = e->type();
  if (type == QEvent::WindowDeactivate) {
    space = false;
    finish();
  }
  if (type == QEvent::KeyPress || type == QEvent::KeyRelease) {
    auto key = static_cast<QKeyEvent *>(e);
    if (key->key() == Qt::Key_Space && !key->isAutoRepeat())
      space = type == QEvent::KeyPress;
  }
  if (busy || !isEnabled())
    return false;
  if (type == QEvent::NativeGesture && drag == None) {
    auto g = static_cast<QNativeGestureEvent *>(e);
    auto p = mapFromScene(g->position());
    if (!contains(p))
      return false;
    if (g->gestureType() == Qt::ZoomNativeGesture) {
      magnify(1 + g->value(), p);
      return true;
    }
    if (g->gestureType() == Qt::PanNativeGesture) {
      doc.center -= g->delta() / doc.zoom;
      update();
      return true;
    }
  }
  if (type == QEvent::TabletPress || type == QEvent::TabletMove ||
      type == QEvent::TabletRelease) {
    auto t = static_cast<QTabletEvent *>(e);
    auto p = mapFromScene(t->position());
    if (type == QEvent::TabletPress && contains(p))
      press(p, t->button(), t->modifiers(),
            t->pointerType() == QPointingDevice::PointerType::Eraser);
    else if (drag != None) {
      move(p);
      if (type == QEvent::TabletRelease)
        finish();
    } else
      return false;
    e->accept();
    return true;
  }
  return false;
}
void Backend::paint(QPainter *p) {
  p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
  p->translate(boundingRect().center());
  p->scale(doc.zoom, doc.zoom);
  p->translate(-doc.center);
  QRectF visible(world({}), world({width(), height()}));
  double step = 32 * std::pow(2., std::ceil(std::log2(.72 / doc.zoom)));
  auto dot = foreground;
  dot.setAlphaF(.17);
  p->setPen(QPen(dot, 1.6 / doc.zoom, Qt::SolidLine, Qt::RoundCap));
  for (double x = std::ceil(visible.left() / step) * step; x < visible.right();
       x += step)
    for (double y = std::ceil(visible.top() / step) * step;
         y < visible.bottom(); y += step)
      p->drawPoint(QPointF(x, y));
  doc.render(p, colors, accent, paper, true, visible,
             mode == 0 ? selection : QSet<int>{}, mark);
  if (drag == Box) {
    p->setPen(QPen(accent, 1 / doc.zoom));
    auto fill = accent;
    fill.setAlphaF(.12);
    p->setBrush(fill);
    p->drawRect(QRectF(origin, world(pointer)).normalized());
  }
}

void Backend::publish(QString type, bool look, bool include) {
  if (busy || drag != None)
    return;
  format = type;
  layout = look;
  captions = include;
  if (type == "sources")
    picker->folder();
  else
    picker->save(QUrl::fromLocalFile(QDir::homePath() + "/" +
                                     (name().isEmpty() ? "Boared" : name()) +
                                     "." + type));
}
int Backend::findMark(QPointF p) const {
  if (doc.show)
    for (int i = doc.lines.size() - 1; i >= 0; i--) {
      auto &s = doc.lines[i];
      if ((doc.mask & (1 << s.ink)) && s.touches(p, 5 / doc.zoom))
        return i;
    }
  return -1;
}
void Backend::edit(bool caption) {
  if (caption && single()) {
    for (auto &c : doc.cards)
      if (selection.contains(c.id)) {
        editing = -3;
        emit editor(2, c.caption, 0, 1, "", false);
        return;
      }
  } else if (mark >= 0) {
    editing = mark;
    auto s = doc.lines[mark];
    emit editor(s.text.isEmpty() ? 0 : 1, s.text, s.ink, s.width, s.font,
                s.bold);
  }
}
void Backend::apply(QString text, int color, double size, QString family,
                    bool bold) {
  auto old = doc;
  if (editing == -3) {
    for (auto &c : doc.cards)
      if (selection.contains(c.id))
        c.caption = text;
  } else {
    if (editing == -2) {
      if (text.trimmed().isEmpty())
        return;
      tool(0);
      selection.clear();
      mark = doc.lines.size();
      doc.lines.append({color, hit(textAt), size, {textAt}});
    } else if (editing < 0 || editing >= doc.lines.size())
      return;
    auto &s = doc.lines[mark];
    s.text = text;
    s.ink = color;
    s.width = size;
    s.font = family;
    s.bold = bold;
    doc.mask |= 1 << color;
    doc.show = true;
  }
  editing = -1;
  commit(old);
}

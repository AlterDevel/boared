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
    else
      save(url.toLocalFile());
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
        past.clear();
        future.clear();
        tool(0);
      });
}
void Backend::read(QStringList files, QPointF pos) {
  auto images = std::make_shared<QList<QImage>>();
  job([images, files] { return Board::images(files, *images); },
      [this, images, pos] { insert(*images, pos); });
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
void Backend::insert(const QList<QImage> &images, QPointF pos) {
  Board old = doc;
  doc.place(images, world(pos));
  selection.clear();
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
    past.clear();
    future.clear();
    tool(0);
    return;
  }
  if (a == "add" || a == "open") {
    adding = a == "add";
    target = pos;
    picker->open(adding);
    return;
  }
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
    doc.arrange();
    fit(doc.bounds());
    selection.clear();
  } else if (a == "all") {
    for (auto &c : doc.cards)
      selection.insert(c.id);
  } else if (a == "clear") {
    selection.clear();
    tool(0);
  } else if (a == "delete") {
    doc.cards.removeIf([&](const Card &c) { return selection.contains(c.id); });
    doc.lines.removeIf(
        [&](const Stroke &s) { return selection.contains(s.anchor); });
    selection.clear();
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
    drag = Erase;
    move(p);
    return;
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
  if (drag == Box) {
    selection.clear();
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
      auto a = s.points.first();
      for (auto b : s.points) {
        auto v = b - a;
        double t = a == b ? 0
                          : qBound(0.,
                                   QPointF::dotProduct(point - a, v) /
                                       QPointF::dotProduct(v, v),
                                   1.);
        if (QLineF(point, a + t * v).length() < 10 / doc.zoom + s.width / 2)
          return true;
        a = b;
      }
      return false;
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
    int id = hit(world(e->position()));
    selection.clear();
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
  if ((!e->pixelDelta().isNull() ||
       e->pointingDevice()->type() == QInputDevice::DeviceType::TouchPad) &&
      !(e->modifiers() & Qt::ControlModifier)) {
    doc.center -=
        QPointF(e->pixelDelta().isNull() ? e->angleDelta() : e->pixelDelta()) /
        doc.zoom;
    update();
  } else
    magnify(std::pow(1.0016, e->angleDelta().y()), e->position());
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
  for (const auto &c : std::as_const(doc.cards)) {
    if (!visible.intersects(c.box))
      continue;
    p->drawImage(c.box, c.image);
    if (selection.contains(c.id) && mode == 0) {
      p->setPen(QPen(accent, 2 / doc.zoom));
      p->drawRect(c.box);
      double d = 5 / doc.zoom;
      p->fillRect(
          QRectF(c.box.bottomRight() - QPointF(d, d), QSizeF(2 * d, 2 * d)),
          accent);
    }
  }
  if (doc.show)
    for (const auto &s : std::as_const(doc.lines))
      if ((doc.mask & (1 << s.ink)) && colors.size() > s.ink) {
        p->setPen(QPen(colors[s.ink].value<QColor>(), s.width, Qt::SolidLine,
                       Qt::RoundCap, Qt::RoundJoin));
        if (s.points.size() == 1)
          p->drawPoint(s.points.first());
        else
          p->drawPolyline(s.points);
      }
  if (drag == Box) {
    p->setPen(QPen(accent, 1 / doc.zoom));
    auto fill = accent;
    fill.setAlphaF(.12);
    p->setBrush(fill);
    p->drawRect(QRectF(origin, world(pointer)).normalized());
  }
}

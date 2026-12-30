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
#include <QSettings>
#include <QtConcurrentRun>
#include <cmath>

Backend::Backend(FilePicker *p) : picker(p ? p : new PortalFilePicker(this)) {
  backupTimer.setSingleShot(true);
  connect(&backupTimer, &QTimer::timeout, this, &Backend::backup);
  animation.setDuration(190);
  animation.setStartValue(0.);
  animation.setEndValue(1.);
  animation.setEasingCurve(QEasingCurve::OutCubic);
  connect(&animation, &QVariantAnimation::valueChanged, this,
          [this] { update(); });
  connect(&animation, &QVariantAnimation::finished, this, [this] {
    startLayout = {};
    emit changed();
  });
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
  auto resize = [this, parent] {
    setSize(parent->size());
    emit changed();
  };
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
        backupTimer.stop();
        autoStatus.clear();
        path = file;
        remember(file);
        saved = doc;
        emit message(tr("Board saved"));
      });
}
void Backend::load(QString file) {
  auto b = std::make_shared<Board>();
  job([b, file] { return Board::load(file, *b); },
      [this, b, file] {
        doc = saved = *b;
        backupTimer.stop();
        autoStatus.clear();
        path = file;
        remember(file);
        selection.clear();
        marks.clear();
        past.clear();
        future.clear();
        tool(0);
        QFile side(recovery());
        if (QFileInfo(side).lastModified() > QFileInfo(file).lastModified() &&
            side.open(QIODevice::ReadOnly) &&
            side.read(64).startsWith("{\"autosave\":true,"))
          emit newerBackup();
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
  if (typing() || busy || drag != None)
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
  marks.clear();
  for (int i = old.cards.size(); i < count(); i++)
    selection.insert(doc.cards[i].id);
  tool(0);
  if (lookbook())
    reflow(true);
  else if (images.size() > 1)
    fit(doc.bounds());
  commit(old);
}
void Backend::commit(const Board &old) {
  if (!(doc == old)) {
    scheduleBackup();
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
  if (typing() || busy || drag != None)
    return;
  mode = m;
  marks.clear();
  if (color >= 0)
    ink = color;
  setCursor((mode == 4 || mode == 5) ? Qt::CrossCursor
            : mode == 1              ? Qt::CrossCursor
            : mode == 2              ? Qt::OpenHandCursor
            : mode == 3              ? Qt::PointingHandCursor
                                     : Qt::ArrowCursor);
  emit changed();
}
void Backend::toggle(int i) {
  if (typing() || busy || drag != None)
    return;
  auto old = doc;
  if (i < 0)
    doc.show = !doc.show;
  else
    doc.mask ^= 1 << i;
  marks.clear();
  commit(old);
}
void Backend::action(QString a) {
  if (typing() || busy || drag != None)
    return;
  auto pos = hover ? pointer : boundingRect().center();
  auto old = doc;
  animation.stop();
  if (a.startsWith("recent:")) {
    load(a.mid(7));
    return;
  }
  if (a == "recover") {
    auto restored = std::make_shared<Board>();
    auto file = recovery();
    job([file, restored] { return Board::load(file, *restored); },
        [this, restored] {
          past.append(doc);
          future.clear();
          doc = *restored;
          selection.clear();
          marks.clear();
          tool(0);
        });
    return;
  }
  if (a == "forget") {
    recent.clear();
    remember({});
    emit changed();
    return;
  }
  if (a == "autosave") {
    autosave = !autosave;
    autoStatus.clear();
    if (!settings.isEmpty())
      QSettings(settings, QSettings::IniFormat).setValue("autosave", autosave);
    if (autosave)
      scheduleBackup();
    else
      backupTimer.stop();
    emit changed();
    return;
  }
  if (a == "snap") {
    snapping = !snapping;
    if (!settings.isEmpty())
      QSettings(settings, QSettings::IniFormat).setValue("snap", snapping);
    emit changed();
    return;
  }
  if (a == "new") {
    doc = saved = Board{};
    backupTimer.stop();
    autoStatus.clear();
    path.clear();
    selection.clear();
    marks.clear();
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
      scheduleBackup();
      selection.clear();
      marks.clear();
      emit changed();
    }
    return;
  }
  if (QStringList{"duplicate", "front", "back", "flip", "left", "top", "right",
                  "bottom"}
          .contains(a)) {
    extra(a);
    if (lookbook() && a == "duplicate")
      reflow();
    commit(old);
    return;
  }
  if (a == "fit" || a == "focus") {
    QRectF r;
    if (a == "focus")
      r = boundsOfSelection();
    fit(r.isEmpty() ? doc.bounds() : r);
  } else if (a == "in" || a == "out" || a == "reset")
    magnify(a == "in"    ? 1.25
            : a == "out" ? .8
                         : 1 / doc.zoom,
            boundingRect().center());
  else if (a == "arrange" && (arrangeable() || lookbook())) {
    if (lookbook()) {
      doc.manual.clear();
      for (auto &s : doc.lines)
        s.manualBox = {};
    } else
      reflow(true);
    selection.clear();
    marks.clear();
  } else if (a == "all") {
    marks.clear();
    if (doc.show)
      for (int i = 0; i < doc.lines.size(); i++)
        if (doc.mask & (1 << doc.lines[i].ink))
          marks.insert(i);
    for (auto &c : doc.cards)
      selection.insert(c.id);
  } else if (a == "clear") {
    selection.clear();
    marks.clear();
    tool(0);
  } else if (a == "delete") {
    for (int i = doc.lines.size() - 1; i >= 0; i--)
      if (marks.contains(i))
        doc.lines.removeAt(i);
    bool active = lookbook();
    for (int id : selection)
      doc.manual.remove(id);
    doc.cards.removeIf([&](const Card &c) { return selection.contains(c.id); });
    doc.lines.removeIf(
        [&](const Stroke &s) { return selection.contains(s.anchor); });
    selection.clear();
    marks.clear();
    if (active)
      reflow();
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
  if (typing() || busy || drag != None)
    return;
  animation.stop();
  guides.clear();
  before = doc;
  start = pointer = p;
  origin = world(p);
  int id = hit(origin);
  if (!eraser && (button != Qt::LeftButton || space || mode == 2)) {
    drag = Pan;
    return;
  }
  if (mode == 3 || eraser) {
    marks.clear();
    drag = Erase;
    move(p);
    return;
  }
  if (mode == 5) {
    for (auto &c : doc.cards)
      if (c.id == id) {
        auto pt = origin - c.box.topLeft();
        int x = qBound(0, int(pt.x() / c.box.width() * c.image.width()),
                       c.image.width() - 1);
        int y = qBound(0, int(pt.y() / c.box.height() * c.image.height()),
                       c.image.height() - 1);
        auto hex =
            c.image.pixelColor(c.flipped ? c.image.width() - 1 - x : x, y)
                .name()
                .toUpper();
        QGuiApplication::clipboard()->setText(hex);
        emit message(tr("Copied %1").arg(hex));
        tool(0);
        return;
      }
    return;
  }
  if (mode == 4) {
    drag = TextBox;
    selection.clear();
    marks.clear();
    emit changed();
    return;
  }
  if (mode == 0) {
    initial = boundsOfSelection();
    if (selected() &&
        QLineF(initial.bottomRight(), origin).length() * doc.zoom < 12) {
      drag = Scale;
      emit changed();
      return;
    }
    int index = findMark(origin);
    onlyMarks = mods & Qt::AltModifier;
    if (onlyMarks || (!id && index < 0)) {
      marks.clear();
      selection.clear();
      drag = Box;
    } else {
      auto &set = index >= 0 ? marks : selection;
      int key = index >= 0 ? index : id;
      if (mods & Qt::ShiftModifier) {
        if (set.contains(key))
          set.remove(key);
        else
          set.insert(key);
      } else if (!set.contains(key)) {
        marks.clear();
        selection.clear();
        set.insert(key);
      }
      if (set.contains(key)) {
        initial = boundsOfSelection();
        drag = Move;
      }
    }
    emit changed();
    return;
  }
  doc.show = true;
  doc.mask |= 1 << ink;
  drag = Draw;
  doc.lines.append({ink, id, 5.5 / doc.zoom, {origin}});
  emit changed();
}
void Backend::move(QPointF p) {
  pointer = p;
  auto point = world(p);
  if (drag == Pan)
    doc.center = before.center - (p - start) / doc.zoom;
  if (drag == Move) {
    if (point == origin) {
      doc = before;
      guides.clear();
    } else
      transformSelection(
          point - origin + snap(initial.translated(point - origin)), 1);
  }
  if (drag == Scale) {
    auto v = initial.bottomRight() - initial.topLeft();
    transformSelection({},
                       qBound(.03,
                              1 + QPointF::dotProduct(point - origin, v) /
                                      qMax(1e-12, QPointF::dotProduct(v, v)),
                              100.));
  }
  if (drag == Box) {
    selection.clear();
    marks.clear();
    auto r = QRectF(origin, point).normalized();
    if (!onlyMarks)
      for (auto &c : doc.cards)
        if (r.intersects(c.box))
          selection.insert(c.id);
    if (doc.show)
      for (int i = 0; i < doc.lines.size(); i++)
        if ((doc.mask & (1 << doc.lines[i].ink)) &&
            r.intersects(doc.lines[i].bounds()))
          marks.insert(i);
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
  if (drag == TextBox) {
    auto r = QRectF(origin, world(pointer)).normalized();
    if (r.width() * doc.zoom < 35 || r.height() * doc.zoom < 22)
      r = QRectF(origin, QSizeF(240, 78) / doc.zoom);
    drag = None;
    tool(0);
    prior = before;
    before = {};
    editing = doc.lines.size();
    marks = {editing};
    doc.show = true;
    doc.mask |= 1 << ink;
    doc.lines.append({ink,
                      0,
                      qMin(24 / doc.zoom, r.height() * .55),
                      {r.topLeft()},
                      "",
                      "Futura",
                      false,
                      r.size()});
    emit changed();
    emit beginText("");
    return;
  }
  bool moved = (drag == Move || drag == Scale) && !(doc == before);
  drag = None;
  guides.clear();
  if (moved && lookbook() && (!selection.empty() || info()["text"].toBool()))
    reflow();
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
    int mark = findMark(world(e->position()));
    if (mark >= 0) {
      marks = {mark};
      selection.clear();
      emit changed();
      edit();
      return;
    }
    int id = hit(world(e->position()));
    selection.clear();
    marks.clear();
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
  if (typing() || busy || drag != None)
    return;
  if ((e->pointingDevice()->type() == QInputDevice::DeviceType::TouchPad ||
       (e->phase() != Qt::NoScrollPhase && !e->pixelDelta().isNull() &&
        e->source() == Qt::MouseEventSynthesizedBySystem)) &&
      !(e->modifiers() & Qt::ControlModifier)) {
    doc.center -=
        QPointF(e->pixelDelta().isNull() ? e->angleDelta() : e->pixelDelta()) /
        doc.zoom;
    emit changed();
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
  if (typing() || busy || !isEnabled())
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
      emit changed();
      return true;
    }
  }
  if (type == QEvent::TabletPress || type == QEvent::TabletMove ||
      type == QEvent::TabletRelease) {
    auto t = static_cast<QTabletEvent *>(e);
    auto p = mapFromScene(t->position());
    if (type == QEvent::TabletPress) {
      auto *bar = parentItem()->findChild<QQuickItem *>("selectionBar");
      if (bar && bar->isVisible() &&
          bar->contains(bar->mapFromScene(t->position())))
        return false;
    }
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
  if (animation.state() == QAbstractAnimation::Running &&
      startLayout.cards.size() == doc.cards.size() &&
      startLayout.lines.size() == doc.lines.size()) {
    double t = animation.currentValue().toDouble();
    Board frame = doc;
    for (int i = 0; i < frame.cards.size(); i++) {
      auto r = startLayout.cards.at(i).box;
      auto b = doc.cards.at(i).box;
      frame.cards[i].box = {r.topLeft() * (1 - t) + b.topLeft() * t,
                            r.size() * (1 - t) + b.size() * t};
    }
    for (int i = 0; i < frame.lines.size(); i++) {
      auto &line = frame.lines[i];
      auto &src = startLayout.lines.at(i);
      if (line.points.size() != src.points.size())
        continue;
      for (int j = 0; j < line.points.size(); j++)
        line.points[j] = src.points[j] * (1 - t) + line.points[j] * t;
      line.width = src.width * (1 - t) + line.width * t;
      if (line.frame.isValid() && src.frame.isValid())
        line.frame = src.frame * (1 - t) + line.frame * t;
    }
    p->resetTransform();
    p->translate(boundingRect().center());
    double z = doc.zoom * t + startLayout.zoom * (1 - t);
    p->scale(z, z);
    auto mid = doc.center * t + startLayout.center * (1 - t);
    p->translate(-mid);
    frame.render(p, colors, accent, paper, true,
                 QRectF(mid - boundingRect().center() / z, size() / z));
    return;
  }
  doc.render(p, colors, accent, paper, true, visible, {}, editing);
  p->setPen(QPen(accent, 1 / doc.zoom, Qt::DashLine));
  for (auto guide : guides)
    p->drawLine(guide);
  if (mode == 0 && selected() && !typing()) {
    p->setPen(QPen(accent, 1.3 / doc.zoom));
    for (auto &c : std::as_const(doc.cards))
      if (selection.contains(c.id))
        p->drawRect(c.box);
    for (int i : marks)
      p->drawRect(doc.lines.at(i).bounds());
    auto box = boundsOfSelection();
    p->drawRect(box);
    double d = 5 / doc.zoom;
    p->fillRect(QRectF(box.bottomRight() - QPointF(d, d), QSizeF(2 * d, 2 * d)),
                accent);
  }
  if (drag == Box || drag == TextBox) {
    p->setPen(QPen(accent, 1 / doc.zoom));
    auto fill = accent;
    fill.setAlphaF(.12);
    p->setBrush(fill);
    p->drawRect(QRectF(origin, world(pointer)).normalized());
  }
}

void Backend::publish(QString type, bool look, bool include) {
  if (typing() || busy || drag != None)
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

void Backend::preferences(QString file) {
  settings = file;
  QSettings store(file, QSettings::IniFormat);
  recent = store.value("recent").toStringList();
  autosave = store.value("autosave", true).toBool();
  snapping = store.value("snap", true).toBool();
  emit changed();
}
void Backend::remember(QString file) {
  if (!file.isEmpty()) {
    file = QFileInfo(file).absoluteFilePath();
    recent.removeAll(file);
    recent.prepend(file);
    recent = recent.mid(0, 8);
  }
  if (!settings.isEmpty())
    QSettings(settings, QSettings::IniFormat).setValue("recent", recent);
}
QPointF Backend::snap(QRectF moving) {
  guides.clear();
  if (!snapping || lookbook())
    return {};
  double dx = 7 / doc.zoom, dy = dx;
  QLineF x, y;
  auto align = [&](QRectF r) {
    for (double a : {moving.left(), moving.center().x(), moving.right()})
      for (double b : {r.left(), r.center().x(), r.right()})
        if (qAbs(b - a) < qAbs(dx)) {
          dx = b - a;
          x = {b, qMin(r.top(), moving.top()) - 12 / doc.zoom, b,
               qMax(r.bottom(), moving.bottom()) + 12 / doc.zoom};
        }
    for (double a : {moving.top(), moving.center().y(), moving.bottom()})
      for (double b : {r.top(), r.center().y(), r.bottom()})
        if (qAbs(b - a) < qAbs(dy)) {
          dy = b - a;
          y = {qMin(r.left(), moving.left()) - 12 / doc.zoom, b,
               qMax(r.right(), moving.right()) + 12 / doc.zoom, b};
        }
  };
  for (auto &c : before.cards)
    if (!selection.contains(c.id))
      align(c.box);
  if (before.show)
    for (int i = 0; i < before.lines.size(); i++) {
      auto &s = before.lines[i];
      if (!marks.contains(i) && !selection.contains(s.anchor) &&
          (before.mask & (1 << s.ink)))
        align(s.bounds());
    }
  if (!x.isNull())
    guides << x;
  if (!y.isNull())
    guides << y;
  return {x.isNull() ? 0 : dx, y.isNull() ? 0 : dy};
}
void Backend::reflow(bool fitView) {
  animation.stop();
  startLayout = doc;
  auto savedBoxes = doc.manual;
  doc.manual.clear();
  doc.arrange();
  for (auto it = savedBoxes.cbegin(); it != savedBoxes.cend(); ++it)
    if (doc.manual.contains(it.key()))
      doc.manual[it.key()] = it.value();
  if (!savedBoxes.empty()) {
    doc.oldCenter = startLayout.oldCenter;
    doc.oldZoom = startLayout.oldZoom;
  }
  if (!fitView && drag == None && !before.cards.empty() &&
      !savedBoxes.empty()) {
    // Reordering a row should not progressively inflate the spread.
    QRectF priorExtent, nextExtent;
    for (const auto &c : before.cards)
      priorExtent |= c.box;
    for (const auto &s : before.lines)
      if (s.isText())
        priorExtent |= s.bounds();
    for (const auto &c : doc.cards)
      nextExtent |= c.box;
    for (const auto &s : doc.lines)
      if (s.isText())
        nextExtent |= s.bounds();
    if (nextExtent.width() > 0 && priorExtent.width() > 0) {
      double scale = priorExtent.width() / nextExtent.width();
      auto translate = [&](QPointF p) {
        return priorExtent.center() + (p - nextExtent.center()) * scale;
      };
      for (auto &c : doc.cards)
        doc.transform(c,
                      QRectF(translate(c.box.topLeft()), c.box.size() * scale));
      for (auto &s : doc.lines)
        if (s.isText()) {
          s.points[0] = translate(s.points[0]);
          s.width *= scale;
          if (s.frame.isValid())
            s.frame *= scale;
        }
    }
  }
  if (fitView)
    fit(doc.bounds());
  if (window())
    animation.start();
}

QString Backend::recovery() const {
  if (path.isEmpty())
    return {};
  QFileInfo f(path);
  return f.dir().filePath(f.completeBaseName() + ".autosave.boared");
}
void Backend::pauseBackup(bool paused) {
  backupPaused = paused;
  if (paused)
    backupTimer.stop();
  else if (dirty())
    scheduleBackup();
}
void Backend::scheduleBackup() {
  if (backupPaused || !autosave || path.isEmpty())
    return;
  autoStatus.clear();
  backupTimer.start(1800);
}
void Backend::backup() {
  if (backupPaused || !autosave || path.isEmpty())
    return;
  if (writing || busy || drag != None) {
    backupTimer.start(600);
    return;
  }
  if (!dirty())
    return;
  auto file = recovery();
  writing = true;
  autoStatus = "writing";
  emit changed();
  auto watcher = new QFutureWatcher<QString>(this);
  auto lock = std::make_shared<QEventLoopLocker>();
  connect(watcher, &QFutureWatcher<QString>::finished, this,
          [this, watcher, file, lock] {
            auto error = watcher->result();
            watcher->deleteLater();
            writing = false;
            if (file != recovery() || !autosave)
              return;
            if (!error.isEmpty()) {
              autoStatus = "error";
              emit message(error);
            } else if (!backupTimer.isActive() && dirty())
              autoStatus = "saved";
            else
              autoStatus.clear();
            emit changed();
          });
  watcher->setFuture(
      QtConcurrent::run([copy = doc, file] { return copy.save(file, true); }));
}

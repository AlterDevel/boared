#include "board.h"
#include "theme.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>
#include <cmath>

int command(QStringList args) {
  bool json = args.removeAll("--json");
  auto cmd = args.value(0);
  QString error;
  Board b;
  if (cmd == "--help" || cmd == "--version") {
    QTextStream(stdout)
        << (cmd == "--help"
                ? "boared [open [FILE.boared]] | create OUTPUT.boared IMAGE... "
                  "| export FILE.boared OUTPUT [--manual|--lookbook] "
                  "[--captions] [--sources] | check FILE.boared | skill "
                  "install [--json]"
                : "Boared 0.2.0")
        << Qt::endl;
    return 0;
  }
  if (cmd == "create" && args.size() >= 3 && args[1].endsWith(".boared")) {
    QList<QImage> images;
    QList<Source> sources;
    error = Board::images(args.mid(2), images, &sources);
    if (error.isEmpty()) {
      b.place(images, {});
      for (int i = 0; i < images.size(); i++)
        b.cards[i].source = sources[i];
      b.arrange();
      auto bounds = b.bounds();
      b.center = bounds.center();
      b.zoom = qMin(990. / bounds.width(), 450. / bounds.height());
      if (QFileInfo::exists(args[1]))
        error = "Output already exists";
      else
        error = b.save(args[1]);
    }
  } else if (cmd == "export" && args.size() >= 3) {
    bool manual = args.removeAll("--manual"),
         look = args.removeAll("--lookbook"),
         caps = args.removeAll("--captions"),
         sources = args.removeAll("--sources");
    QString type =
        sources ? "sources" : QFileInfo(args.value(2)).suffix().toLower();
    if (args.size() != 3 || (manual && look) ||
        (!sources && QFileInfo::exists(args[2])))
      error = "Invalid arguments or output exists";
    else if ((error = Board::load(args[1], b)).isEmpty()) {
      if (manual)
        b.restore();
      if (look)
        b.arrange();
      Theme t;
      auto inks = t.inks();
      error =
          b.output(args[2], type, caps, inks, t.foreground(), t.background());
    }
  } else if (cmd == "check" && args.size() == 2)
    error = Board::load(args[1], b);
  else if (args == QStringList{"skill", "install"}) {
    auto dir = QDir::homePath() + "/.agents/skills/boared";
    QFile source(":/agent.md");
    QSaveFile out(dir + "/SKILL.md");
    out.setDirectWriteFallback(false);
    if (QFileInfo::exists(out.fileName()) || !QDir().mkpath(dir) ||
        !source.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly) ||
        out.write(source.readAll()) != source.size() || !out.commit())
      error = "Cannot install skill at " + out.fileName();
  } else
    error = "Invalid arguments. See boared --help";
  bool ok = error.isEmpty();
  QTextStream out(ok ? stdout : stderr);
  if (json)
    out << QJsonDocument(QJsonObject{{"ok", ok},
                                     {"error", error},
                                     {"images", b.cards.size()},
                                     {"strokes", b.lines.size()}})
               .toJson(QJsonDocument::Compact);
  else
    out << (ok ? "OK" : error);
  out << Qt::endl;
  return ok ? 0 : 1;
}

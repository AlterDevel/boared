#include "board.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

int command(QStringList args) {
  bool json = args.removeAll("--json");
  auto cmd = args.value(0);
  QString error;
  Board b;
  if (cmd == "--help" || cmd == "--version") {
    QTextStream(stdout)
        << (cmd == "--help"
                ? "boared [open [FILE.boared]] | create OUTPUT.boared IMAGE... "
                  "| check FILE.boared | skill install [--json]"
                : "Boared 0.1.0")
        << Qt::endl;
    return 0;
  }
  if (cmd == "create" && args.size() >= 3 && args[1].endsWith(".boared")) {
    QList<QImage> images;
    error = Board::images(args.mid(2), images);
    if (error.isEmpty()) {
      b.place(images, {});
      b.arrange();
      auto bounds = b.bounds();
      b.center = bounds.center();
      b.zoom = qMin(990. / bounds.width(), 450. / bounds.height());
      if (QFileInfo::exists(args[1]))
        error = "Output already exists";
      else
        error = b.save(args[1]);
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

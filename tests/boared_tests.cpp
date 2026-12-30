#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class BoaredTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void lookbookAndUndo() {
        Backend b;
        b.setSize({960,600});
        QList<QImage> images;
        for(int i=1;i<=16;i++){
            QImage im(40+i*6,110-i*3,QImage::Format_RGB32);
            im.fill(Qt::red);
            images << im;
        }
        b.insert(images,{480,300});
        auto original=b.board();
        b.action("arrange");
        auto layout=b.board();
        QCOMPARE(layout.cards.size(),16);
        for(auto &c: layout.cards){
            QVERIFY(c.box.isValid());
            QVERIFY(qAbs(c.box.width()/c.box.height()-double(c.image.width())/c.image.height())<.00001);
            for(auto &other: layout.cards)if(c.id!=other.id)QVERIFY(!c.box.intersects(other.box));
        }
        b.action("undo");
        QVERIFY(original==b.board());
        b.action("redo");
        QVERIFY(layout==b.board());
        b.action("undo");
        b.action("undo");
        QVERIFY(!b.dirty());
    }
    void pickerRoundTrip(){
        struct Picker:FilePicker{
            QUrl target;
            void open(bool) override {emit openSelected({target});}
            void folder() override {emit exportSelected(target);}
            void save(const QUrl&) override {emit exportSelected(target);}
        } picker;
        QTemporaryDir dir;
        Backend b(&picker);
        b.setSize({960,600});
        QImage im(64,64,QImage::Format_RGB32);im.fill(Qt::blue);
        auto png=dir.filePath("test.png");QVERIFY(im.save(png));
        picker.target=QUrl::fromLocalFile(png);
        b.action("add");
        QTRY_COMPARE(b.count(),1);
        b.action("in");b.toggle(2);
        picker.target=QUrl::fromLocalFile(dir.filePath("test.boared"));
        b.action("save");
        QTRY_VERIFY(!b.dirty());
        QVERIFY(QFile::remove(png));
        b.action("new");QCOMPARE(b.count(),0);
        b.action("open");
        QTRY_COMPARE(b.count(),1);
        QCOMPARE(b.mask(),251);
        QCOMPARE(b.zoom(),1.25);
        b.action("all");b.action("delete");QVERIFY(b.empty());
        b.action("undo");QVERIFY(!b.dirty());
    }
    void layoutToggleAndExport(){
        Board b,loaded;
        QTemporaryDir tmp;
        QImage image(120,80,QImage::Format_RGB32);image.fill(Qt::blue);
        b.place({image,image,image},{0,0});
        b.cards[0].box.translate(500,20);
        b.cards[0].caption="The caption";
        b.lines.append({6,1,25,{b.cards[0].box.center()},"A label","Sans Serif",true});
        auto original=b;
        b.arrange();
        QVERIFY(b.cards[0].box.left()>b.cards[1].box.left());
        QCOMPARE(b.save(tmp.filePath("file.boared")),QString());
        QCOMPARE(Board::load(tmp.filePath("file.boared"),loaded),QString());
        loaded.restore();
        QCOMPARE(loaded.cards[0].box,original.cards[0].box);
        QCOMPARE(loaded.lines.first().text,QString("A label"));
        QCOMPARE(loaded.lines.first().points.first(),original.cards[0].box.center());
        QCOMPARE(loaded.cards[0].caption,QString("The caption"));
        for(QString type:QStringList{"png","html","pdf","sources"}){
            auto dest=tmp.filePath("output."+type);
            QCOMPARE(loaded.output(dest,type,true,{},Qt::black,Qt::white),QString());
            if(type=="sources")QCOMPARE(QDir(dest).entryList(QDir::Files).size(),3);
            else QVERIFY(QFileInfo(dest).size()>100);
        }
    }
    void recentsAndPreferences(){
        QTemporaryDir tmp;
        auto settings=tmp.filePath("session.ini"),file=tmp.filePath("work.boared");
        Board sample;
        QVERIFY(sample.save(file).isEmpty());
        Backend first;first.preferences(settings);first.load(file);
        QTRY_COMPARE(first.property("recent").toStringList(),QStringList{file});
        first.action("snap");
        Backend second;second.preferences(settings);
        QCOMPARE(second.property("recent").toStringList(),QStringList{file});
        QVERIFY(!second.property("snapping").toBool());
        second.action("forget");first.preferences(settings);
        QVERIFY(first.property("recent").toStringList().isEmpty());
    }
    void recoveryIsSeparate(){
        QTemporaryDir tmp;
        auto file=tmp.filePath("Client.boared");
        Board sample;
        QVERIFY(sample.save(file).isEmpty());
        Backend b;b.load(file);QTRY_COMPARE(b.name(),QString("Client"));
        b.toggle(0);
        QTRY_COMPARE(b.property("autoStatus").toString(),QString("saved"));
        Board copy;
        QVERIFY(Board::load(b.recovery(),copy).isEmpty());
        QCOMPARE(copy.mask,254);
        QVERIFY(Board::load(file,copy).isEmpty());
        QCOMPARE(copy.mask,255);
        QVERIFY(b.dirty());
        b.toggle(1);
        QTRY_COMPARE(b.property("autoStatus").toString(),QString("saved"));
        QVERIFY(Board::load(b.recovery(),copy).isEmpty());QCOMPARE(copy.mask,252);
        Backend fresh;QSignalSpy offered(&fresh,&Backend::newerBackup);fresh.load(file);
        QTRY_COMPARE(offered.count(),1);
        fresh.action("recover");QTRY_COMPARE(fresh.mask(),252);QVERIFY(fresh.dirty());
        b.action("save");QTRY_VERIFY(!b.dirty());
        QVERIFY(Board::load(file,copy).isEmpty());QCOMPARE(copy.mask,252);
    }
    void liveLookbook(){
        Backend b;b.setSize({960,660});
        QImage im(180,120,QImage::Format_RGB32);im.fill(Qt::red);
        b.insert({im,im},{480,330});
        b.action("arrange");QVERIFY(b.lookbook());
        b.insertPalette(Backend::palette({im}));QCOMPARE(b.count(),3);
        auto boxes=b.board().cards;
        for(auto&c:boxes)for(auto&o:boxes)if(c.id!=o.id)QVERIFY(!c.box.intersects(o.box));
        b.action("arrange");QVERIFY(!b.lookbook());QVERIFY(b.board().cards==boxes);
        Board text;
        text.lines.append({0,0,18,{{0,0}},"# Title","Georgia",false,{280,120}});
        text.lines.append({1,0,22,{{25,15}},"**Bold**","Futura",false,{180,110}});
        text.arrange();
        QVERIFY(!text.lines.first().bounds().intersects(text.lines.last().bounds()));
    }
    void sampledColors(){
        QImage large(600,600,QImage::Format_ARGB32),small(10,10,QImage::Format_ARGB32);
        large.fill(Qt::red);small.fill(Qt::blue);
        auto result=Backend::palette({large,small});
        QCOMPARE(result.size(),2);
        for(auto v:result)QCOMPARE(v.toMap()["share"].toInt(),50);
        small.fill(Qt::transparent);QVERIFY(Backend::palette({small}).empty());
        small.setPixelColor(2,2,Qt::green);
        QCOMPARE(Backend::palette({small}).first().toMap()["hex"].toString(),QString("#00FF00"));
    }
    void portableBoard(){
        QTemporaryDir dir;
        Board b,loaded;
        QImage im(25,60,QImage::Format_ARGB32); im.fill(Qt::green);
        b.place({im},{10,20});
        b.lines.append({1,1,3,{{10,20},{22,43}}});
        b.arrange();
        QCOMPARE(b.lines.first().points.first(),b.cards.first().box.center());
        b.mask=5;b.show=false;b.center={133,422};b.zoom=1.5;
        auto path=dir.filePath("x.boared");
        QCOMPARE(b.save(path),QString());
        QCOMPARE(Board::load(path,loaded),QString());
        QCOMPARE(loaded.center,b.center);
        QCOMPARE(loaded.zoom,b.zoom);
        QCOMPARE(loaded.cards.first().image.pixelColor(0,0),QColor(Qt::green));
        QCOMPARE(loaded.mask,5);QVERIFY(!loaded.show);
        QVERIFY(loaded.lines==b.lines);
        QVERIFY(write(path,"{}"));
        QVERIFY(!Board::load(path,loaded).isEmpty());
        QCOMPARE(loaded.cards.size(),1);
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto canvas=item(window->contentItem(),"canvas");
        QVERIFY(canvas);
        QPoint center=canvas->mapToScene(canvas->boundingRect().center()).toPoint();
        QImage im(100,100,QImage::Format_RGB32);im.fill(Qt::green);
        backend.insert({im},backend.boundingRect().center());
        QTest::keyClick(window,Qt::Key_D);
        QTest::mousePress(window,Qt::LeftButton,{},center);
        QTest::mouseMove(window,center+QPoint(35,0));
        QTest::mouseRelease(window,Qt::LeftButton,{},center+QPoint(35,0));
        QCOMPARE(backend.board().lines.size(),1);
        QCOMPARE(backend.board().lines.first().anchor,1);
        QTest::keyClick(window,Qt::Key_A);
        QVERIFY(!backend.shown());
        backend.toggle(0);
        QCOMPARE(backend.mask(),254);
        backend.toggle(0);
        backend.toggle(-1);
        QTest::keyClick(window,Qt::Key_V);
        auto drag=[&](QPoint p,QPoint delta){
            QTest::mousePress(window,Qt::LeftButton,{},p);
            QTest::mouseMove(window,p+delta);
            QTest::mouseRelease(window,Qt::LeftButton,{},p+delta);
        };
        drag(center+QPoint(0,40),{50,20});
        QCOMPARE(backend.board().cards.first().box.center(),QPointF(50,20));
        QCOMPARE(backend.board().lines.first().points.first(),QPointF(50,20));
        drag(center+QPoint(200,170),{30,30});
        QCOMPARE(backend.board().cards.first().box.width(),330.);
        QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
        QCOMPARE(backend.board().cards.first().box.width(),300.);
        QTest::keyClick(window,Qt::Key_E);
        drag(center+QPoint(50,20),{1,1});
        QVERIFY(backend.board().lines.isEmpty());
        QTest::keyPress(window,Qt::Key_Space);
        drag(center,{60,60});
        QTest::keyRelease(window,Qt::Key_Space);
        QCOMPARE(backend.board().center,QPointF(-60,-60));
        QPointingDevice pen("Tablet",42,QInputDevice::DeviceType::Stylus,QPointingDevice::PointerType::Pen,QInputDevice::Capability::Position,1,1);
        QTest::keyClick(window,Qt::Key_3);
        auto tablet=[&](QEvent::Type type,QPoint pos){
            QTabletEvent event(type,&pen,pos,pos,.6,0,0,0,0,0,{},type==QEvent::TabletMove?Qt::NoButton:Qt::LeftButton,type==QEvent::TabletRelease?Qt::NoButton:Qt::LeftButton);
            QCoreApplication::sendEvent(window,&event);
        };
        tablet(QEvent::TabletPress,center);
        tablet(QEvent::TabletMove,center+QPoint(20,0));
        tablet(QEvent::TabletRelease,center+QPoint(20,10));
        QCOMPARE(backend.board().lines.size(),1);
        QCOMPARE(backend.board().lines.first().ink,2);
        QCOMPARE(backend.board().lines.first().points.size(),3);
        QPointingDevice pad("Touchpad",43,QInputDevice::DeviceType::TouchPad,QPointingDevice::PointerType::Finger,QInputDevice::Capability::Position,2,1);
        QNativeGestureEvent pinch(Qt::ZoomNativeGesture,&pad,2,center,center,center,.25,{});
        QCoreApplication::sendEvent(window,&pinch);
        QCOMPARE(backend.zoom(),1.25);
        QWheelEvent scroll(center,center,{25,0},{},Qt::NoButton,{},Qt::ScrollUpdate,false,Qt::MouseEventNotSynthesized,&pad);
        QCoreApplication::sendEvent(window,&scroll);
        QCOMPARE(backend.board().center,QPointF(-80,-60));
        QWheelEvent wheel(center,center,{0,20},{0,120},Qt::NoButton,{},Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(window,&wheel);
        QVERIFY(backend.zoom()>1.25);
        QTest::keyClick(window,Qt::Key_T);
        drag(center,{230,90});
        QVERIFY(backend.typing());
        auto fonts=window->findChild<QObject*>("fonts");
        QCOMPARE(fonts->property("count").toInt(),4);
        auto content=window->findChild<QObject*>("inlineText");
        QVERIFY(content);
        QTest::keyClick(window,Qt::Key_D);
        QCOMPARE(content->property("text").toString(),QString("d"));
        QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
        QVERIFY(QMetaObject::invokeMethod(fonts,"activated",Q_ARG(int,3)));
        QVERIFY(QMetaObject::invokeMethod(content,"prefix",Q_ARG(QVariant,QVariant("# "))));
        QCOMPARE(content->property("text").toString(),QString("# d"));
        QCOMPARE(backend.board().lines.last().spans.first().toArray().at(0).toInt(),2);
        QVERIFY(QMetaObject::invokeMethod(content,"prefix",Q_ARG(QVariant,QVariant(""))));
        QCOMPARE(backend.board().lines.last().spans.size(),1);
        backend.style("border",true);
        backend.style("bold",true);
        backend.style("font","Noto Serif");
        if(qEnvironmentVariableIsSet("BOARED_EDITOR_SHOT")){QTest::qWait(100);window->grabWindow().save(qEnvironmentVariable("BOARED_EDITOR_SHOT"));}
        QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);
        QTRY_VERIFY(!backend.typing());
        QCOMPARE(backend.board().lines.last().text,QString("d"));
        QVERIFY(backend.board().lines.last().border);
        auto file=dir.filePath("type.boared");
        QVERIFY(backend.board().save(file).isEmpty());
        Board typed;QVERIFY(Board::load(file,typed).isEmpty());
        QCOMPARE(typed.lines.last().spans.first().toArray().at(2).toString(),QString("Kalameh"));
        QCOMPARE(backend.board().lines.last().font,QString("Noto Serif"));
        QTest::mousePress(window,Qt::LeftButton,Qt::AltModifier,center-QPoint(55,140));
        QTest::mouseMove(window,center+QPoint(260,125));
        QTest::mouseRelease(window,Qt::LeftButton,Qt::AltModifier,center+QPoint(260,125));
        QCOMPARE(backend.info()["marks"].toInt(),2);
        QCOMPARE(backend.info()["images"].toInt(),0);
        backend.style("ink",5);
        for(auto&s:backend.board().lines)QCOMPARE(s.ink,5);
        auto box=backend.info()["box"].toRectF();
        drag(canvas->mapToScene(box.bottomRight()).toPoint(),{60,30});
        QVERIFY(backend.info()["box"].toRectF().width()>box.width());
        backend.action("duplicate");QCOMPARE(backend.board().lines.size(),4);
        backend.action("delete");QCOMPARE(backend.board().lines.size(),2);
        backend.action("all");backend.action("flip");QVERIFY(backend.board().cards.first().flipped);
        backend.action("duplicate");QCOMPARE(backend.count(),2);
        backend.action("back");QCOMPARE(backend.board().cards.first().id,2);
        backend.action("front");QCOMPARE(backend.board().cards.last().id,2);
        backend.action("all");backend.action("top");
        QCOMPARE(backend.board().cards.first().box.top(),backend.board().cards.last().box.top());
        backend.action("new");backend.insert({im,im},backend.boundingRect().center());
        backend.action("clear");
        drag(center-QPoint(190,0),{0,5});
        QCOMPARE(backend.board().cards.first().box.top(),backend.board().cards.last().box.top());
        backend.action("snap");drag(center-QPoint(190,0),{0,5});
        QCOMPARE(backend.board().cards.first().box.top()-backend.board().cards.last().box.top(),5./backend.zoom());
        backend.action("arrange");QTest::qWait(250);
        auto first=backend.board().cards.first().box.center();
        auto last=backend.board().cards.last().box.center();
        drag(center+((first-backend.board().center)*backend.zoom()).toPoint(),((last-first+QPointF(45,0))*backend.zoom()).toPoint());
        QVERIFY(backend.board().cards.first().box.left()>backend.board().cards.last().box.left());
        QVERIFY(backend.lookbook());
        QTest::keyClick(window,Qt::Key_Q);
        auto *confirm=window->findChild<QObject *>("confirm");
        QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window,Qt::Key_Escape);
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QVERIFY(backend.dirty());

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(BoaredTests)
#include "boared_tests.moc"

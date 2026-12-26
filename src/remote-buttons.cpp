// SPDX-License-Identifier: MIT
// Copyright (c) 2026 namakoto (https://github.com/namakoto)
// Remote buttons: press a button, pick what it does. A button can send any key (udev hwdb file,
// written by remote-buttons-apply as root), or do a window action or run a command: it then sends a
// spare key (F13-F18) that a labwc keybind in the user's rc.xml acts on. Nothing stays running.
#include <QtWidgets>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include "keys.h"   // kKeys, made by build.sh from the kernel's key names

struct Map { QString vendor, product, scan, action; };
static const char *kConf = "/etc/udev/hwdb.d/90-remote-buttons.hwdb";
static const QList<QPair<QString, QString>> kActions = {
    {"Right click", "btn_right"}, {"Middle click", "btn_middle"}, {"Menu key", "compose"}, {"Back", "back"},
    {"Full screen (F11)", "f11"}, {"Video full screen (F)", "f"}, {"Home page", "homepage"}, {"Escape", "esc"}, {"Enter", "enter"}, {"Play / pause", "playpause"},
    {"Volume up", "volumeup"}, {"Volume down", "volumedown"}, {"Mute", "mute"}, {"Do nothing", "reserved"}};

// Spare keys and the names labwc knows them by.
static const QList<QPair<QString, QString>> kSpare = {{"f13", "XF86Tools"}, {"f14", "XF86Launch5"},
    {"f15", "XF86Launch6"}, {"f16", "XF86Launch7"}, {"f17", "XF86Launch8"}, {"f18", "XF86Launch9"}};
// Label shown, then the labwc action it stands for. "Execute" asks for the command.
static const QList<QPair<QString, QString>> kWindow = {{"Window: full screen on/off", "ToggleFullscreen"},
    {"Window: maximize on/off", "ToggleMaximize"}, {"Window: close", "Close"}, {"Window: next", "NextWindow"},
    {"Run a command…", "Execute"}};
static const char *kBegin = "<!-- remote-buttons begin -->", *kEnd = "<!-- remote-buttons end -->";
struct Bind { QString action, command; };   // keyed by spare key name

static QString rcPath() { return QDir::homePath() + "/.config/labwc/rc.xml"; }

static QMap<QString, Bind> loadBinds() {
    QMap<QString, Bind> out;
    QFile f(rcPath());
    if (!f.open(QIODevice::ReadOnly)) return out;
    QString s = QString::fromUtf8(f.readAll());
    QRegularExpression re("<keybind key=\"(\\w+)\"><action name=\"(\\w+)\"(?: command=\"([^\"]*)\")?/></keybind>");
    int a = s.indexOf(kBegin), b = s.indexOf(kEnd);
    if (a < 0 || b < a) return out;
    for (auto it = re.globalMatch(s.mid(a, b - a)); it.hasNext();) {
        auto m = it.next();
        QString cmd = m.captured(3).replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&amp;", "&");
        for (auto &k : kSpare) if (k.second == m.captured(1)) out[k.first] = {m.captured(2), cmd};
    }
    return out;
}

// Replace our block just before </keyboard>, keeping a copy of the file, and tell labwc to reread it.
static bool saveBinds(const QMap<QString, Bind> &binds) {
    QFile f(rcPath());
    if (!f.open(QIODevice::ReadOnly)) return false;
    QString s = QString::fromUtf8(f.readAll()); f.close();
    int a = s.indexOf(kBegin), b = s.indexOf(kEnd);
    if (a >= 0 && b > a) s.remove(a, b + int(strlen(kEnd)) + 1 - a);
    int at = s.lastIndexOf("</keyboard>");
    if (at < 0) return false;
    QString block = QString(kBegin) + "\n";
    for (auto &k : kSpare) {
        if (!binds.contains(k.first)) continue;
        const Bind &bd = binds[k.first];
        block += QString("<keybind key=\"%1\"><action name=\"%2\"").arg(k.second, bd.action);
        if (!bd.command.isEmpty()) block += " command=\"" + bd.command.toHtmlEscaped() + "\"";
        block += "/></keybind>\n";
    }
    s.insert(at, block + kEnd + "\n");
    QFile::remove(rcPath() + ".before-remote"); QFile::copy(rcPath(), rcPath() + ".before-remote");
    QSaveFile out(rcPath());
    if (!out.open(QIODevice::WriteOnly)) return false;
    out.write(s.toUtf8());
    if (!out.commit()) return false;
    QProcess::startDetached("labwc", {"--reconfigure"});
    return true;
}

static QList<Map> load() {
    QList<Map> out;
    QFile f(kConf);
    if (!f.open(QIODevice::ReadOnly)) return out;
    QRegularExpression head("^evdev:input:b0003v([0-9A-F]{4})p([0-9A-F]{4})"), key("^ KEYBOARD_KEY_([0-9a-f]+)=(\\w+)");
    QString v, p;
    while (!f.atEnd()) {
        QString line = QString::fromLatin1(f.readLine());
        if (auto m = head.match(line); m.hasMatch()) { v = m.captured(1); p = m.captured(2); }
        else if (auto k = key.match(line); k.hasMatch()) out << Map{v, p, k.captured(1), k.captured(2)};
    }
    return out;
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QWidget win; win.setWindowTitle("Remote buttons");
    auto *layout = new QVBoxLayout(&win);
    auto *status = new QLabel("Choose Detect, then press the button you want to change.");
    status->setWordWrap(true);
    auto *detect = new QPushButton("Detect a button");
    auto *action = new QComboBox; for (auto &a : kActions) action->addItem(a.first, a.second);
    for (auto &w : kWindow) action->addItem(w.first, "labwc:" + w.second);
    action->insertSeparator(action->count());
    for (const char *k : kKeys) action->addItem(QString("Key: %1").arg(k), QString(k));
    action->setEditable(true); action->setInsertPolicy(QComboBox::NoInsert);   // type to search
    action->completer()->setFilterMode(Qt::MatchContains);
    action->completer()->setCompletionMode(QCompleter::PopupCompletion);
    auto *add = new QPushButton("Assign"); add->setEnabled(false);
    auto *list = new QListWidget;
    auto *remove = new QPushButton("Remove selected"), *close = new QPushButton("Close");
    layout->addWidget(status); layout->addWidget(detect);
    auto *row = new QHBoxLayout; row->addWidget(action, 1); row->addWidget(add); layout->addLayout(row);
    layout->addWidget(list, 1);
    auto *bottom = new QHBoxLayout; bottom->addWidget(remove); bottom->addStretch(); bottom->addWidget(close); layout->addLayout(bottom);

    QList<Map> maps = load();
    QMap<QString, Bind> binds = loadBinds();
    Map found;
    bool listening = false;
    QElapsedTimer since;
    QTimer timeout; timeout.setSingleShot(true);

    auto show = [&] {
        list->clear();
        for (auto &m : maps) {
            int i = action->findData(m.action);
            QString what = i < 0 ? m.action : action->itemText(i);
            if (binds.contains(m.action)) {
                const Bind bd = binds[m.action];
                int j = action->findData("labwc:" + bd.action);
                what = bd.command.isEmpty() ? (j < 0 ? bd.action : action->itemText(j)) : "Run: " + bd.command;
            }
            list->addItem(QString("Button %1  →  %2").arg(m.scan, what));
        }
    };
    auto save = [&](const QList<Map> &next) {
        QByteArray in;
        for (auto &m : next) in += (m.vendor + " " + m.product + " " + m.scan + " " + m.action + "\n").toLatin1();
        QProcess p;
        p.start("pkexec", {"/usr/local/libexec/remote-buttons-apply"});
        p.write(in); p.closeWriteChannel();
        if (!p.waitForFinished(20000) || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
            status->setText("Could not save: " + QString::fromLocal8Bit(p.readAllStandardError()).trimmed());
            return;
        }
        maps = next;
        // Drop keybinds whose spare key no button sends any more.
        auto used = binds;
        for (const QString &k : used.keys())
            if (std::none_of(maps.begin(), maps.end(), [&](const Map &m) { return m.action == k; })) binds.remove(k);
        if (binds.size() != used.size()) saveBinds(binds);
        show();
        status->setText("Saved. The remote reconnects for a second.");
    };

    // Every input device with keys; reopened on each Detect because saving reconnects the remote.
    QList<QSocketNotifier *> watchers;
    auto stop = [&] {
        listening = false; detect->setEnabled(true);
        for (auto *n : watchers) { n->setEnabled(false); ::close(n->socket()); n->deleteLater(); }
        watchers.clear();
    };
    QObject::connect(detect, &QPushButton::clicked, [&] {
        stop(); listening = true; detect->setEnabled(false); add->setEnabled(false); since.start();
        status->setText("Press the button now…");
        for (const QString &name : QDir("/dev/input").entryList({"event*"}, QDir::System)) {
            int fd = ::open(("/dev/input/" + name).toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
            if (fd < 0) continue;
            input_id id{};
            if (ioctl(fd, EVIOCGID, &id) < 0 || id.bustype != BUS_USB) { ::close(fd); continue; }
            auto *n = new QSocketNotifier(fd, QSocketNotifier::Read, &win);
            watchers << n;
            auto scan = std::make_shared<quint32>(0);
            QObject::connect(n, &QSocketNotifier::activated, [&, fd, id, scan, n] {
                input_event e;
                ssize_t got;
                while (n->isEnabled() && (got = read(fd, &e, sizeof e)) == sizeof e) {
                    if (e.type == EV_MSC && e.code == MSC_SCAN) *scan = e.value;
                    if (e.type != EV_KEY || e.value != 1 || since.elapsed() < 700) continue;
                    if (e.code == BTN_LEFT) { status->setText("That is the left click; it stays as it is. Press another button."); continue; }
                    if (!*scan) continue;
                    found = {QString("%1").arg(id.vendor, 4, 16, QChar('0')).toUpper(), QString("%1").arg(id.product, 4, 16, QChar('0')).toUpper(),
                             QString::number(*scan, 16), {}};
                    status->setText(QString("Got button %1. Pick what it should do, then Assign.").arg(found.scan));
                    add->setEnabled(true); timeout.stop();
                    QTimer::singleShot(0, &win, stop);
                    n->setEnabled(false);
                }
                if (got < 0 && errno != EAGAIN) n->setEnabled(false);
            });
        }
        timeout.start(10000);
    });
    QObject::connect(&timeout, &QTimer::timeout, [&] {
        stop(); status->setText("Nothing received. That button may only work inside the remote; try another.");
    });
    QObject::connect(add, &QPushButton::clicked, [&] {
        QList<Map> next;
        for (auto &m : maps) if (!(m.vendor == found.vendor && m.product == found.product && m.scan == found.scan)) next << m;
        int i = action->findText(action->currentText(), Qt::MatchExactly);
        if (i < 0) { status->setText("Pick an entry from the list."); return; }
        found.action = action->itemData(i).toString();
        if (found.action.startsWith("labwc:")) {
            Bind bd{found.action.mid(6), {}};
            if (bd.action == "Execute") {
                bd.command = QInputDialog::getText(&win, "Run a command", "Command to run when pressed:").trimmed();
                if (bd.command.isEmpty()) return;
            }
            QString spare;
            for (auto &k : kSpare)
                if (std::none_of(next.begin(), next.end(), [&](const Map &m) { return m.action == k.first; })) { spare = k.first; break; }
            if (spare.isEmpty()) { status->setText("All six action slots are used; remove one first."); return; }
            binds[spare] = bd;
            if (!saveBinds(binds)) { binds.remove(spare); status->setText("Could not write " + rcPath()); return; }
            found.action = spare;
        }
        next << found; add->setEnabled(false); save(next);
    });
    QObject::connect(remove, &QPushButton::clicked, [&] {
        int i = list->currentRow();
        if (i < 0 || i >= maps.size()) return;
        QList<Map> next = maps; next.removeAt(i); save(next);
    });
    QObject::connect(close, &QPushButton::clicked, &win, &QWidget::close);

    show(); win.resize(420, 320); win.show();
    int r = app.exec(); stop(); return r;
}

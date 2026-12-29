#include "permissions.h"

#include <KLocalizedString>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class PermissionsTest : public QObject
{
    Q_OBJECT

    /** The titles, with their level in front. */
    static QStringList titles(const QString &metadata)
    {
        QStringList result;
        const QVariantList all = Permissions::describe(PermissionSet(metadata));
        for (const QVariant &one : all) {
            result.append(one.toMap()[u"level"_s].toString() + u' ' + one.toMap()[u"title"_s].toString());
        }
        return result;
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setLanguages({u"en"_s});
    }

    void describe_data()
    {
        QTest::addColumn<QString>("metadata");
        QTest::addColumn<QStringList>("expected");
        QTest::newRow("nothing") << u"[Application]\nname=a.b.c\n"_s << QStringList{u"0 No network"_s, u"0 No access to your files"_s};
        QTest::newRow("usual") << u"[Context]\nshared=network;ipc;\nsockets=wayland;fallback-x11;pulseaudio;\nfilesystems=xdg-config/kdeglobals:ro;\n"_s
                               << QStringList{u"0 Sound"_s, u"0 Network"_s, u"0 No access to your files"_s};
        QTest::newRow("home") << u"[Context]\nfilesystems=home;xdg-download;\n"_s << QStringList{u"2 Your personal folder"_s, u"0 No network"_s};
        QTest::newRow("everything") << u"[Context]\nfilesystems=xdg-music;host:ro;\ndevices=all;\n"_s
                                    << QStringList{u"2 All your files"_s, u"1 All devices"_s, u"0 No network"_s};
        QTest::newRow("taken away") << u"[Context]\nfilesystems=!host;\n"_s << QStringList{u"0 No network"_s, u"0 No access to your files"_s};
        QTest::newRow("folders") << u"[Context]\nfilesystems=xdg-download;/mnt;\n"_s << QStringList{u"1 Some of your folders"_s, u"0 No network"_s};
        QTest::newRow("out of the sandbox") << u"[Session Bus Policy]\norg.freedesktop.Flatpak=talk\n"_s
                                            << QStringList{u"2 Leave the sandbox"_s, u"0 No network"_s, u"0 No access to your files"_s};
        QTest::newRow("keys and passwords") << u"[Context]\nsockets=ssh-auth;\n[Session Bus Policy]\norg.kde.kwalletd6=talk\n"_s
                                            << QStringList{u"2 Your keys"_s, u"1 Saved passwords"_s, u"0 No network"_s, u"0 No access to your files"_s};
        QTest::newRow("only X11") << u"[Context]\nsockets=x11;\n"_s << QStringList{u"1 Old window system"_s, u"0 No network"_s, u"0 No access to your files"_s};
    }
    void describe()
    {
        QFETCH(QString, metadata);
        QFETCH(QStringList, expected);
        QCOMPARE(titles(metadata), expected);
    }

    void detail()
    {
        const auto detail = [](const QString &places) {
            return Permissions::describe(PermissionSet("[Context]\nfilesystems="_L1 + places))[0].toMap()[u"detail"_s].toString();
        };
        QVERIFY(detail(u"home:ro;"_s).contains(u"not change"_s));
        QVERIFY(detail(u"home;"_s).contains(u"delete"_s));
        QCOMPARE(detail(u"xdg-download;/mnt:ro;"_s), u"/mnt (only reading), Downloads"_s);
    }

    void read()
    {
        PermissionSet set(
            u"[Context]\nsockets=x11;if:wayland:has-wayland;\nfilesystems=~/Work/;xdg-music:ro;home/Games;host;\n[Session Bus Policy]\norg.a.B=talk\n[Environment]\nA=1\nB=2\n"_s);
        QCOMPARE(set.value(u"sockets"_s, u"x11"_s), u"on"_s);
        QCOMPARE(set.value(u"sockets"_s, u"wayland"_s), u"on"_s);
        QCOMPARE(set.value(u"sockets"_s, u"cups"_s), u"off"_s);
        QCOMPARE(set.value(u"filesystems"_s, u"~/Work"_s), u"rw"_s);
        QCOMPARE(set.value(u"filesystems"_s, u"~/Games"_s), u"rw"_s);
        QCOMPARE(set.value(u"filesystems"_s, u"xdg-music"_s), u"ro"_s);
        QCOMPARE(set.value(u"environment"_s, u"A"_s), u"1"_s);

        set.merge(u"[Context]\nsockets=!x11;\nfilesystems=!~/Work;\nunset-environment=A;\n[Session Bus Policy]\norg.a.B=none\n"_s);
        QVERIFY(!set.isOn(u"sockets"_s, u"x11"_s));
        QVERIFY(!set.isOn(u"filesystems"_s, u"~/Work"_s));
        QVERIFY(set.isOn(u"filesystems"_s, u"host"_s));
        QVERIFY(!set.isOn(u"session"_s, u"org.a.B"_s));
        QVERIFY(set.value(u"environment"_s, u"A"_s).isNull());

        set.merge(u"[Context]\nfilesystems=home:ro;!host:reset;\n"_s);
        QCOMPARE(set.all(u"filesystems"_s), (QMap<QString, QString>{{u"home"_s, u"ro"_s}}));
        set.merge(u"This is not such a file"_s);
        QVERIFY(set.isOn(u"filesystems"_s, u"home"_s));
    }

    void valid()
    {
        QVERIFY(PermissionSet::isValid(u"filesystems"_s, u"~/My folder"_s, u"ro"_s));
        QVERIFY(PermissionSet::isValid(u"filesystems"_s, u"xdg-download/x"_s, u"rw"_s));
        QVERIFY(PermissionSet::isValid(u"session"_s, u"org.kde.*"_s, u"talk"_s));
        QVERIFY(PermissionSet::isValid(u"environment"_s, u"GDK_SCALE"_s, u"2"_s));
        QVERIFY(PermissionSet::isValid(u"persistent"_s, u".app"_s, u"on"_s));
        QVERIFY(!PermissionSet::isValid(u"filesystems"_s, u"folder"_s, u"rw"_s));
        QVERIFY(!PermissionSet::isValid(u"filesystems"_s, u"~/a;host"_s, u"rw"_s));
        QVERIFY(!PermissionSet::isValid(u"filesystems"_s, u"~/../other"_s, u"rw"_s));
        QVERIFY(!PermissionSet::isValid(u"filesystems"_s, u"~/a:ro"_s, u"rw"_s));
        QVERIFY(!PermissionSet::isValid(u"filesystems"_s, u"~/a"_s, u"on"_s));
        QVERIFY(!PermissionSet::isValid(u"session"_s, u"one"_s, u"talk"_s));
        QVERIFY(!PermissionSet::isValid(u"environment"_s, u"A B"_s, u"2"_s));
        QVERIFY(!PermissionSet::isValid(u"sockets"_s, u"!x11"_s, u"on"_s));
        QVERIFY(!PermissionSet::isValid(u"anything"_s, u"x11"_s, u"on"_s));
    }

    /** Only what is different from what came is written, and what was there and is not ours stays. */
    void write()
    {
        QTemporaryDir folder;
        const QString id = u"org.test.App"_s;
        const QString asked = u"[Context]\nshared=network;\nfilesystems=home;xdg-music:ro;\n[Session Bus Policy]\norg.a.B=talk\n[Environment]\nA=1\n"_s;
        const Overrides overrides(folder.path(), folder.filePath(u"system"_s));
        const QString path = folder.filePath(u"overrides/"_s + id);
        const auto contents = [&] {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
        };
        const auto set = [&](const QString &kind, const QString &name, const QString &value) {
            return overrides.set(id, asked, kind, name, value);
        };
        const auto value = [&](const QString &kind, const QString &name) {
            return overrides.current(id, asked).value(kind, name);
        };

        QCOMPARE(set(u"shared"_s, u"network"_s, u"on"_s), QString()); // as it was
        QVERIFY(!QFile::exists(path));
        QCOMPARE(set(u"shared"_s, u"network"_s, u"off"_s), QString());
        QCOMPARE(contents().trimmed(), u"[Context]\nshared=!network;"_s);
        QCOMPARE(set(u"shared"_s, u"network"_s, u"on"_s), QString());
        QVERIFY(!QFile::exists(path));

        QCOMPARE(set(u"filesystems"_s, u"home"_s, u"ro"_s), QString());
        QCOMPARE(set(u"filesystems"_s, u"xdg-music"_s, u"off"_s), QString());
        QCOMPARE(set(u"filesystems"_s, u"~/Work"_s, u"rw"_s), QString());
        QCOMPARE(set(u"session"_s, u"org.a.B"_s, u"none"_s), QString());
        QCOMPARE(set(u"environment"_s, u"A"_s, QString()), QString());
        QCOMPARE(set(u"environment"_s, u"B"_s, u"two words"_s), QString());
        QCOMPARE(value(u"filesystems"_s, u"home"_s), u"ro"_s);
        QCOMPARE(value(u"filesystems"_s, u"xdg-music"_s), u"off"_s);
        QCOMPARE(value(u"filesystems"_s, u"~/Work"_s), u"rw"_s);
        QCOMPARE(value(u"session"_s, u"org.a.B"_s), u"none"_s);
        QVERIFY(value(u"environment"_s, u"A"_s).isNull());
        QCOMPARE(value(u"environment"_s, u"B"_s), u"two words"_s);
        const QVariantMap report = Permissions::report(overrides.current(id, asked), overrides.original(id, asked));
        QCOMPARE(report[u"changed"_s].toInt(), 6);
        QCOMPARE(report[u"folders"_s].toList().size(), 2); // also the one that was taken away

        QCOMPARE(overrides.restore(id, u"environment"_s, u"A"_s), QString());
        QCOMPARE(value(u"environment"_s, u"A"_s), u"1"_s);
        QCOMPARE(overrides.restore(id, u"filesystems"_s, u"~/Work"_s), QString());
        QCOMPARE(value(u"filesystems"_s, u"~/Work"_s), u"off"_s);
        QCOMPARE(overrides.restoreAll(id), QString());
        QVERIFY(!QFile::exists(path));

        // Of another program, such as Flatseal.
        const auto fill = [&](const QByteArray &text) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(text) == text.size();
        };
        QVERIFY(fill("# mine\n[Context]\nsomething=new;\nfilesystems=!host:reset;\nsockets=x11;if:x11:!has-wayland;\n\n[Policy x]\na=b\n"));
        QCOMPARE(value(u"filesystems"_s, u"home"_s), u"off"_s);
        QCOMPARE(set(u"filesystems"_s, u"home"_s, u"rw"_s), QString()); // as it came, but not as the file leaves it
        QCOMPARE(value(u"filesystems"_s, u"home"_s), u"rw"_s);
        QCOMPARE(value(u"filesystems"_s, u"xdg-music"_s), u"off"_s);
        QCOMPARE(set(u"sockets"_s, u"x11"_s, u"off"_s), QString());
        for (const auto kept : {"# mine"_L1, "something=new;"_L1, "!host:reset;"_L1, "[Policy x]\na=b"_L1}) {
            QVERIFY2(contents().contains(kept), qPrintable(contents()));
        }
        QVERIFY(!contents().contains("x11"_L1));

        QVERIFY(fill("not a file of this kind"));
        QVERIFY(!set(u"shared"_s, u"network"_s, u"off"_s).isEmpty());
        QCOMPARE(contents(), u"not a file of this kind"_s);
        QVERIFY(!overrides.set(u"../../x"_s, asked, u"shared"_s, u"network"_s, u"off"_s).isEmpty());
    }
};

QTEST_GUILESS_MAIN(PermissionsTest)
#include "permissionstest.moc"

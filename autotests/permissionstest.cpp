#include "permissions.h"

#include <KLocalizedString>
#include <QTest>

using namespace Qt::StringLiterals;

class PermissionsTest : public QObject
{
    Q_OBJECT

    /** The titles, with their level in front. */
    static QStringList titles(const QString &metadata)
    {
        QStringList result;
        const QVariantList all = Permissions::describe(metadata);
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
            return Permissions::describe("[Context]\nfilesystems="_L1 + places)[0].toMap()[u"detail"_s].toString();
        };
        QVERIFY(detail(u"home:ro;"_s).contains(u"not change"_s));
        QVERIFY(detail(u"home;"_s).contains(u"delete"_s));
        QCOMPARE(detail(u"xdg-download;/mnt;xdg-download:ro;"_s), u"Downloads, /mnt"_s);
    }
};

QTEST_GUILESS_MAIN(PermissionsTest)
#include "permissionstest.moc"

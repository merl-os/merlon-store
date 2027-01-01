#include "application.h"
#include "fakerepository.h"
#include "updatenotice.h"

#include <KLocalizedString>
#include <QApplication>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
QStringList s_complaints;

void listen(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    // What our files say, and not what is missing in the place where the test runs.
    if (type != QtDebugMsg && type != QtInfoMsg && (message.contains("qrc:/qt/qml/org/appstore"_L1) || QByteArrayView(context.file).contains("org/appstore"))) {
        s_complaints << message;
    }
    fprintf(stderr, "%s\n", qPrintable(message));
}

/** The first item that is seen and has this text. */
QQuickItem *withText(QQuickItem *parent, const QString &text)
{
    if (!parent->isVisible()) {
        return nullptr;
    }
    if (parent->property("text").toString() == text) {
        return parent;
    }
    const auto children = parent->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = withText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

/** The first one that is seen and has this property with a true value. */
QQuickItem *withProperty(QQuickItem *parent, const char *name)
{
    if (!parent->isVisible()) {
        return nullptr;
    }
    if (parent->property(name).toBool()) {
        return parent;
    }
    const auto children = parent->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = withProperty(child, name)) {
            return found;
        }
    }
    return nullptr;
}
}

/** The whole program, with a repository made here. WINDOWTEST_SHOTS=<folder> saves a picture of each page. */
class WindowTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_folder;
    std::unique_ptr<FakeRepository> m_repository;
    std::unique_ptr<Application> m_application;
    bool m_flatpak = false;

    QQuickItem *text(const QString &text) const
    {
        return withText(m_application->window()->contentItem(), text);
    }
    /** The switch that is next to this text. */
    QQuickItem *switchOf(const QString &title) const
    {
        QQuickItem *found = nullptr;
        for (QQuickItem *item = text(title); item && !found; item = item->parentItem()) {
            found = withProperty(item, "checkable");
        }
        return found;
    }
    void click(QQuickItem *item) const
    {
        QTest::mouseClick(m_application->window(), Qt::LeftButton, {}, item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setLanguages({u"en"_s});
        QVERIFY(m_folder.isValid());
        for (const char *name : {"HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME"}) {
            qputenv(name, m_folder.filePath(QString::fromLatin1(name)).toUtf8());
        }
        FakeRepository::isolate(m_folder);
        m_flatpak = FakeRepository::isPossible();
        if (m_flatpak) {
            m_repository = std::make_unique<FakeRepository>(m_folder.path());
            QVERIFY(m_repository->addRuntime());
            QVERIFY(m_repository->addApp(u"org.test.Writer"_s, u"Writer"_s, "1.0"));
            QVERIFY(m_repository->publish());
            // Where the program looks for the remotes.
            const QString remotes = m_folder.filePath(u"XDG_DATA_HOME/appstore/remotes/"_s);
            QVERIFY(QDir().mkpath(remotes));
            QVERIFY(QFile::copy(m_repository->remoteFile(u"flathub"_s, u"Flathub"_s), remotes + "flathub.flatpakrepo"_L1));
            QVERIFY(QFile::copy(m_repository->remoteFile(u"flatpark"_s, u"FlatPark"_s), remotes + "flatpark.flatpakrepo"_L1));
        }
        qInstallMessageHandler(listen);
        m_application = std::make_unique<Application>();
        QVERIFY(m_application->load());
        m_application->window()->resize(1100, 760);
        QVERIFY(QTest::qWaitForWindowExposed(m_application->window()));
    }

    void cleanup()
    {
        QCOMPARE(s_complaints, QStringList());
    }

    void cleanupTestCase()
    {
        m_application.reset();
        qInstallMessageHandler(nullptr);
    }

    void address_data()
    {
        QTest::addColumn<QString>("argument");
        QTest::addColumn<QString>("page");
        QTest::newRow("page") << u"library"_s << u"library"_s;
        QTest::newRow("ours") << u"appstore:games"_s << u"games"_s;
        QTest::newRow("ours, an app") << u"appstore:app/org.kde.kate"_s << u"app/org.kde.kate"_s;
        QTest::newRow("appstream") << u"appstream://org.kde.kate.desktop"_s << u"app/org.kde.kate"_s;
        QTest::newRow("flathub.org") << u"flatpak+https://dl.flathub.org/repo/appstream/org.kde.kate.flatpakref"_s << u"app/org.kde.kate"_s;
        QTest::newRow("not a name") << u"appstream:../../etc"_s << QString();
        QTest::newRow("there is no file") << u"/nowhere/org.kde.kate.flatpakref"_s << QString();
    }
    void address()
    {
        QFETCH(QString, argument);
        QTEST(Application::page(argument), "page");
    }

    void file()
    {
        const QString path = m_folder.filePath(u"download (1).flatpakref"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Flatpak Ref]\nName=org.kde.kate\nUrl=https://nowhere.org/repo\n");
        file.close();
        QCOMPARE(Application::page(path), u"app/org.kde.kate"_s);
        QCOMPARE(Application::page(QUrl::fromLocalFile(path).toString()), u"app/org.kde.kate"_s);
    }

    void updateNames()
    {
        const auto names = [](const QStringList &all) {
            QVariantList updates;
            for (const QString &name : all) {
                updates.append(QVariantMap{{u"name"_s, name}});
            }
            return UpdateNotice::names(updates);
        };
        QCOMPARE(names({u"A"_s}), u"A"_s);
        QCOMPARE(names({u"A"_s, u"B"_s, u"C"_s}), u"A, B, C"_s);
        QCOMPARE(names({u"A"_s, u"B"_s, u"C"_s, u"D"_s}), u"A, B, C and one more"_s);
        QCOMPARE(names({u"A"_s, u"B"_s, u"C"_s, u"D"_s, u"E"_s}), u"A, B, C and 2 more"_s);
    }

    void pages_data()
    {
        QTest::addColumn<QString>("page");
        for (const char *page : {"home",
                                 "apps",
                                 "games",
                                 "library",
                                 "packages",
                                 "settings",
                                 "system",
                                 "search/writer",
                                 "search/nothing",
                                 "app/org.test.Writer",
                                 "app/org.test.Nothing",
                                 "permissions/org.test.Nothing"}) {
            QTest::newRow(page) << QString::fromLatin1(page);
        }
    }
    /** Each one opens, wide and narrow, and does not complain. */
    void pages()
    {
        QFETCH(QString, page);
        QQuickWindow *window = m_application->window();
        m_application->show(page);
        for (const int width : {640, 1100}) {
            window->resize(width, 760);
            QTest::qWait(250);
            if (const QString folder = qEnvironmentVariable("WINDOWTEST_SHOTS"); !folder.isEmpty()) {
                QVERIFY(window->grabWindow().save(u"%1/%2-%3.png"_s.arg(folder, QString(page).replace(u'/', u'-')).arg(width)));
            }
        }
    }

    /** From the button of its page to the library, and back. */
    void installAndRemove()
    {
        if (!m_flatpak) {
            QSKIP("flatpak is not installed");
        }
        m_application->show(u"app/org.test.Writer"_s);
        QTRY_VERIFY(text(u"Install"_s));
        QTest::qWait(300); // until everything is in its place
        click(text(u"Install"_s));
        QTRY_VERIFY(text(u"Open"_s));
        m_application->show(u"library"_s);
        QTRY_VERIFY(text(u"Installed (1)"_s));
        QTRY_VERIFY(text(u"Writer"_s));

        // Update from the library: clicking Update moves it out of pending updates into Downloads.
        QVERIFY(m_repository->addApp(u"org.test.Writer"_s, u"Writer"_s, "2.0"));
        QVERIFY(m_repository->publish());
        QTest::qWait(300);
        click(text(u"Get updates"_s));
        QTRY_VERIFY(text(u"1 update available"_s));
        QTRY_VERIFY(text(u"Update"_s));
        QTest::qWait(100);
        click(text(u"Update"_s));
        QVERIFY(!text(u"1 update available"_s));
        QVERIFY(!text(u"Update"_s));
        QVERIFY(text(u"Downloads"_s));
        QTRY_VERIFY(text(u"Updated"_s));
        QTRY_VERIFY(text(u"Updates"_s));

        // Its permissions, changed and as they came.
        const QString overrides = m_folder.filePath(u"user/overrides/org.test.Writer"_s);
        const auto written = [&] {
            QFile file(overrides);
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
        };
        m_application->window()->resize(1100, 1500);
        m_application->show(u"permissions/org.test.Writer"_s);
        QTRY_VERIFY(text(u"Permissions of Writer"_s));
        QTest::qWait(300);
        QVERIFY(!text(u"Restore all"_s));
        click(switchOf(u"Network"_s));
        QTRY_VERIFY(text(u"Restore all"_s));
        QVERIFY(written().contains("shared=!network"_L1));
        // The card stays open when there is something new in it.
        click(text(u"Environment variables"_s));
        QTRY_VERIFY(text(u"Add"_s));
        QTest::qWait(100);
        QQuickItem *add = text(u"Add"_s);
        QTest::mouseClick(m_application->window(), Qt::LeftButton, {}, add->mapToScene(QPointF(-40, add->height() / 2)).toPoint());
        for (const char key : "NAME=value") {
            if (key) {
                QTest::keyClick(m_application->window(), key);
            }
        }
        QTest::keyClick(m_application->window(), Qt::Key_Return);
        QTRY_VERIFY(written().contains("NAME=value"_L1));
        QTRY_VERIFY(text(u"NAME"_s));
        QVERIFY(text(u"Add"_s));
        if (const QString folder = qEnvironmentVariable("WINDOWTEST_SHOTS"); !folder.isEmpty()) {
            QVERIFY(m_application->window()->grabWindow().save(folder + "/permissions.png"_L1));
        }
        click(switchOf(u"Network"_s));
        QTRY_VERIFY(!written().contains("network"_L1));
        click(text(u"Restore all"_s));
        QTRY_VERIFY(text(u"Restore"_s));
        QTest::qWait(300);
        click(text(u"Restore"_s));
        QTRY_VERIFY(!text(u"Restore all"_s));
        QVERIFY(!QFile::exists(overrides));
        m_application->window()->resize(1100, 760);

        m_application->show(u"app/org.test.Writer"_s);
        QTRY_VERIFY(text(u"Uninstall"_s));
        QTest::qWait(300);
        click(text(u"Uninstall"_s));
        QTRY_VERIFY(text(u"Uninstall Writer?"_s));
        QTest::qWait(300); // it opens little by little
        QQuickItem *question = text(u"Uninstall Writer?"_s);
        while (question->parentItem() && !withText(question, u"Cancel"_s)) {
            question = question->parentItem();
        }
        QQuickItem *button = withText(question, u"Uninstall"_s);
        QVERIFY(button);
        QVERIFY(button->height() > 10); // DialogButtonBox leaves them without one
        click(button);
        QTRY_VERIFY(text(u"Install"_s));
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(u"appstore"_s);
    WindowTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "windowtest.moc"

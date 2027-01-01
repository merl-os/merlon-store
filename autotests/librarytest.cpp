#include "library.h"
#include "catalog.h"
#include "fakerepository.h"

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;

/** Installs, updates and removes, with the real Flatpak and a repository made here. */
class LibraryTest : public QObject
{
    Q_OBJECT

    const QString m_id = u"org.test.Writer"_s;
    QTemporaryDir m_folder;
    std::unique_ptr<FakeRepository> m_repository;
    std::unique_ptr<Library> m_library;

    QString state(const QString &id) const
    {
        return m_library->state(id)[u"state"_s].toString();
    }
    static QString ref(const QString &id)
    {
        return "app/"_L1 + id + u'/' + QString::fromLatin1(FakeRepository::arch()) + "/stable"_L1;
    }
    void install(const QString &id)
    {
        m_library->install(id, u"Name"_s, u"flathub"_s, ref(id));
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KLocalizedString::setLanguages({u"en"_s});
        if (!FakeRepository::isPossible()) {
            QSKIP("flatpak is not installed");
        }
        QVERIFY(m_folder.isValid());
        // What an application stores is in there too.
        qputenv("HOME", m_folder.path().toUtf8());
        FakeRepository::isolate(m_folder);
        m_repository = std::make_unique<FakeRepository>(m_folder.path());
        QVERIFY(m_repository->addRuntime());
        QVERIFY(m_repository->addApp(m_id, u"Writer"_s, "1.0"));
        QVERIFY(m_repository->addApp(u"org.test.Painter"_s, u"Painter"_s, "3.0"));
        QVERIFY(m_repository->publish());
    }

    void init()
    {
        m_library = std::make_unique<Library>(QString(), false);
        m_library->start({m_repository->remoteFile(u"flathub"_s, u"Flathub"_s)});
        QTRY_VERIFY(!m_library->isChecking());
        QCOMPARE(m_library->checkError(), QString());
        connect(m_library.get(), &Library::failed, this, [](const QString &message) {
            qInfo("%s", qPrintable(message));
        });
    }

    void cleanup()
    {
        m_library.reset();
    }

    void remotes()
    {
        QCOMPARE(m_library->remotes().size(), 1);
        QCOMPARE(m_library->remotes()[0].toMap()[u"title"_s], u"Flathub"_s);
        QVERIFY(m_library->remotes()[0].toMap()[u"enabled"_s].toBool());
        m_library->setRemoteEnabled(u"flathub"_s, false);
        QTRY_VERIFY(!m_library->remotes()[0].toMap()[u"enabled"_s].toBool());
        m_library->setRemoteEnabled(u"flathub"_s, true);
        QTRY_VERIFY(m_library->remotes()[0].toMap()[u"enabled"_s].toBool());
    }

    /** From the repository to what the store shows. */
    void catalogue()
    {
        Catalog catalog(m_folder.filePath(u"cache"_s));
        connect(m_library.get(), &Library::remotesListed, &catalog, &Catalog::setRemotes);
        m_library->setRemoteEnabled(u"flathub"_s, true); // so that it tells them again
        QTRY_VERIFY(catalog.isReady());
        QTRY_COMPARE(catalog.count(), 2);
        QCOMPARE(catalog.search(u"writer"_s), QStringList{m_id});
        QCOMPARE(catalog.details(m_id)[u"ref"_s].toString(), ref(m_id));
    }

    void details()
    {
        QSignalSpy spy(m_library.get(), &Library::detailsFound);
        m_library->askDetails(m_id, u"flathub"_s, ref(m_id));
        QVERIFY(spy.wait());
        const QVariantMap details = spy[0][0].toMap();
        QCOMPARE(details[u"id"_s], m_id);
        QCOMPARE(details[u"error"_s].toString(), QString());
        QVERIFY(!details[u"download"_s].toString().isEmpty());
        QVERIFY(!details[u"permissions"_s].toMap()[u"summary"_s].toList().isEmpty());

        m_library->askDetails(u"org.test.Nothing"_s, u"flathub"_s, ref(u"org.test.Nothing"_s));
        QVERIFY(spy.wait());
        QVERIFY(!spy[1][0].toMap()[u"error"_s].toString().isEmpty());
    }

    void cancelBeforeItStarts()
    {
        install(u"org.test.Painter"_s);
        install(m_id);
        QCOMPARE(m_library->active(), 2);
        m_library->cancelApp(m_id);
        QTRY_COMPARE(m_library->active(), 0);
        QCOMPARE(state(u"org.test.Painter"_s), u"installed"_s);
        QCOMPARE(state(m_id), u"none"_s);
        // Twice is once.
        m_library->remove(u"org.test.Painter"_s, false);
        m_library->remove(u"org.test.Painter"_s, false);
        QCOMPARE(m_library->active(), 1);
        QTRY_COMPARE(m_library->active(), 0);
        QCOMPARE(state(u"org.test.Painter"_s), u"none"_s);
        m_library->clearFinished();
        QVERIFY(m_library->jobs().isEmpty());
    }

    void installUpdateAndRemove()
    {
        const QString data = m_folder.filePath(u".var/app/"_s);
        QSignalSpy failures(m_library.get(), &Library::failed);
        install(m_id);
        QVERIFY(state(m_id) == "queued"_L1 || state(m_id) == "working"_L1);
        QTRY_COMPARE(state(m_id), u"installed"_s);
        QCOMPARE(m_library->remoteOf(m_id), u"flathub"_s);
        const QVariantList installed = m_library->installed();
        QCOMPARE(installed.size(), 1); // and not the runtime
        QCOMPARE(installed[0].toMap()[u"version"_s], u"1.0"_s);
        QVERIFY(m_library->updates().isEmpty());

        QVERIFY(m_repository->addApp(m_id, u"Writer"_s, "2.0"));
        QVERIFY(m_repository->publish());
        m_library->check();
        QTRY_COMPARE(state(m_id), u"update"_s);
        QCOMPARE(m_library->updates().size(), 1);
        m_library->updateAll();
        QTRY_COMPARE(state(m_id), u"installed"_s);
        QCOMPARE(m_library->installed()[0].toMap()[u"version"_s], u"2.0"_s);
        QVERIFY(m_library->updates().isEmpty());

        // Its data goes only if it is said, and that of the others never.
        for (const QString &id : {m_id, u"org.test.Other"_s}) {
            QVERIFY(QDir().mkpath(data + id + "/config"_L1));
        }
        m_library->remove(m_id, false);
        QTRY_COMPARE(state(m_id), u"none"_s);
        QVERIFY(QFileInfo::exists(data + m_id));
        // Neither does the runtime stay behind.
        QVERIFY(QDir(m_folder.filePath(u"user/runtime/org.test.Platform"_s)).isEmpty());

        install(m_id);
        QTRY_COMPARE(state(m_id), u"installed"_s);
        m_library->remove(m_id, true);
        QTRY_COMPARE(state(m_id), u"none"_s);
        QTRY_VERIFY(!QFileInfo::exists(data + m_id));
        QVERIFY(QFileInfo::exists(data + "org.test.Other/config"_L1));
        QCOMPARE(failures.size(), 0);
    }

    /** What is being updated leaves updates() while active, and returns if cancelled. */
    void updatingNotPending()
    {
        const QString painter = u"org.test.Painter"_s;
        QSignalSpy failures(m_library.get(), &Library::failed);
        install(m_id);
        install(painter);
        QTRY_COMPARE(state(m_id), u"installed"_s);
        QTRY_COMPARE(state(painter), u"installed"_s);

        QVERIFY(m_repository->addApp(m_id, u"Writer"_s, "3.0"));
        QVERIFY(m_repository->addApp(painter, u"Painter"_s, "4.0"));
        QVERIFY(m_repository->updateRuntime("v2"));
        QVERIFY(m_repository->publish());
        m_library->check();
        QTRY_VERIFY(!m_library->isChecking());
        QCOMPARE(m_library->updates().size(), 3);

        // Both apps leave pending updates as soon as their jobs are queued; only shared components remain.
        m_library->update(m_id);
        m_library->update(painter);
        QCOMPARE(m_library->active(), 2);
        QCOMPARE(m_library->updates().size(), 1);
        QCOMPARE(m_library->updates()[0].toMap()[u"id"_s].toString(), QString());

        // Cancelling the queued app puts it back in pending updates while the first one finishes.
        m_library->cancelApp(painter);
        QTRY_COMPARE(m_library->active(), 0);
        QCOMPARE(state(m_id), u"installed"_s);
        QCOMPARE(state(painter), u"update"_s);
        const QVariantList remaining = m_library->updates();
        QVERIFY(std::ranges::any_of(remaining, [&](const QVariant &item) {
            return item.toMap()[u"id"_s].toString() == painter;
        }));
        QVERIFY(std::ranges::none_of(remaining, [&](const QVariant &item) {
            return item.toMap()[u"id"_s].toString() == m_id;
        }));

        // Update all hides both apps and shared components immediately.
        QVERIFY(m_repository->updateRuntime("v3"));
        QVERIFY(m_repository->publish());
        m_library->check();
        QTRY_VERIFY(!m_library->isChecking());
        QCOMPARE(m_library->updates().size(), 2);
        m_library->updateAll();
        QCOMPARE(m_library->active(), 2);
        QVERIFY(m_library->updates().isEmpty());
        QTRY_COMPARE(m_library->active(), 0);
        QCOMPARE(state(painter), u"installed"_s);
        QVERIFY(m_library->updates().isEmpty());

        // Shared components alone also leave pending updates while updating.
        QVERIFY(m_repository->updateRuntime("v4"));
        QVERIFY(m_repository->publish());
        m_library->check();
        QTRY_VERIFY(!m_library->isChecking());
        QCOMPARE(m_library->updates().size(), 1);
        QCOMPARE(m_library->updates()[0].toMap()[u"id"_s].toString(), QString());
        m_library->update(QString());
        QCOMPARE(m_library->active(), 1);
        QVERIFY(m_library->updates().isEmpty());
        QTRY_COMPARE(m_library->active(), 0);
        QVERIFY(m_library->updates().isEmpty());

        m_library->remove(m_id, false);
        m_library->remove(painter, false);
        QTRY_COMPARE(state(m_id), u"none"_s);
        QTRY_COMPARE(state(painter), u"none"_s);
        QCOMPARE(failures.size(), 0);
    }

    /** What Flatpak itself understands of what is written. */
    void permissions()
    {
        const auto flatpak = [&] {
            QProcess process;
            process.start(u"flatpak"_s, {u"info"_s, u"--user"_s, u"--show-permissions"_s, m_id});
            process.waitForFinished();
            return QString::fromUtf8(process.readAllStandardOutput());
        };
        QVERIFY(m_library->permissions(m_id).isEmpty());
        install(m_id);
        QTRY_COMPARE(state(m_id), u"installed"_s);
        QCOMPARE(m_library->permissions(m_id)[u"changed"_s].toInt(), 0);
        QVERIFY(flatpak().contains("shared=network;"_L1));

        QSignalSpy failures(m_library.get(), &Library::failed);
        m_library->setPermission(m_id, u"shared"_s, u"network"_s, u"off"_s);
        m_library->setPermission(m_id, u"filesystems"_s, u"~/My work"_s, u"ro"_s);
        m_library->setPermission(m_id, u"session"_s, u"org.test.Other"_s, u"talk"_s);
        m_library->setPermission(m_id, u"environment"_s, u"NAME"_s, u"a; b"_s);
        QCOMPARE(m_library->permissions(m_id)[u"changed"_s].toInt(), 4);
        const QString now = flatpak();
        QVERIFY2(!now.contains("shared=network"_L1), qPrintable(now));
        for (const auto line : {"~/My work:ro;"_L1, "org.test.Other=talk"_L1, "NAME=a; b"_L1}) {
            QVERIFY2(now.contains(line), qPrintable(now));
        }
        m_library->restorePermissions(m_id);
        QCOMPARE(m_library->permissions(m_id)[u"changed"_s].toInt(), 0);
        QVERIFY(flatpak().contains("shared=network;"_L1));
        QCOMPARE(failures.size(), 0);
        m_library->remove(m_id, false);
        QTRY_COMPARE(state(m_id), u"none"_s);
    }

    void failure()
    {
        QSignalSpy failures(m_library.get(), &Library::failed);
        install(u"org.test.Nothing"_s);
        QVERIFY(failures.wait());
        QCOMPARE(state(u"org.test.Nothing"_s), u"failed"_s);
        QVERIFY(!m_library->state(u"org.test.Nothing"_s)[u"error"_s].toString().isEmpty());
        QCOMPARE(m_library->active(), 0);
    }

    /** What is under way is cancelled, and it does not wait for ever. */
    void close()
    {
        install(m_id);
        m_library.reset();
    }
};

QTEST_GUILESS_MAIN(LibraryTest)
#include "librarytest.moc"

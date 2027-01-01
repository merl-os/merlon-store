#include "ostree.h"

#include <KLocalizedString>
#include <QCoreApplication>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

/** Unit and state-machine tests for Ostree, using a fake rpm-ostree executable. */
class OstreeTest : public QObject
{
    Q_OBJECT

    // Not in /tmp, where programs may not be allowed to run.
    QTemporaryDir m_folder{QCoreApplication::applicationDirPath() + "/ostreeXXXXXX"_L1};

    void program(const QString &name, const QByteArray &script) const
    {
        QFile file(m_folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("#!/bin/sh\n" + script);
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    void write(const QString &name, const QByteArray &contents) const
    {
        QFile file(m_folder.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
    QString read(const QString &name) const
    {
        QFile file(m_folder.filePath(name));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setLanguages({u"en"_s});
        qputenv("PATH", QByteArray(m_folder.path().toUtf8() + ":/usr/bin:/bin"));
        qputenv("FAKE", m_folder.path().toUtf8());
        program(u"rpm-ostree"_s,
                "case $1 in\n"
                "status)\n"
                "  cat $FAKE/status.json;;\n"
                "cancel)\n"
                "  echo cancel >> $FAKE/calls\n"
                "  touch $FAKE/cancelled;;\n"
                "upgrade)\n"
                "  echo \"$@\" >> $FAKE/calls\n"
                "  if [ \"$2\" = \"--check\" ]; then\n"
                "    [ -e $FAKE/check-fail ] && { echo 'error: Network unreachable' >&2; exit 1; }\n"
                "    if [ -e $FAKE/check-update.json ]; then\n"
                "      cp $FAKE/check-update.json $FAKE/status.json\n"
                "      exit 0\n"
                "    fi\n"
                "    exit 77\n"
                "  fi\n"
                "  echo 'Receiving metadata objects... done'\n"
                "  if [ -e $FAKE/slow ]; then\n"
                "    i=0\n"
                "    while [ $i -lt 50 ] && [ ! -e $FAKE/cancelled ]; do sleep 0.05; i=$((i+1)); done\n"
                "    [ -e $FAKE/cancelled ] && { echo 'error: Transaction cancelled' >&2; exit 1; }\n"
                "  fi\n"
                "  [ -e $FAKE/fail ] && { echo 'error: Disk full' >&2; exit 1; }\n"
                "  cp $FAKE/next.json $FAKE/status.json;;\n"
                "*) echo \"$@\" >> $FAKE/calls;;\n"
                "esac");
        write(u"marker"_s, "");
    }

    void init()
    {
        write(u"status.json"_s, R"({"deployments": [{"booted": true, "checksum": "aaa", "requested-packages": ["htop"]}]})");
        for (const QString &file : {u"calls"_s, u"fail"_s, u"check-fail"_s, u"check-update.json"_s, u"next.json"_s, u"slow"_s, u"cancelled"_s}) {
            QFile::remove(m_folder.filePath(file));
        }
    }

    void parseDeployments()
    {
        QVERIFY(!Ostree::parseStatus("nonsense").valid);
        QVERIFY(!Ostree::parseStatus(R"({"deployments": []})").valid);

        const Ostree::Status staged = Ostree::parseStatus(R"({
            "transaction": ["Upgrade", ":1.42"],
            "deployments": [
                {"booted": false, "checksum": "bbb", "requested-packages": ["zsh"]},
                {"booted": true, "checksum": "aaa", "requested-packages": ["htop"]}
            ]
        })");
        QVERIFY(staged.valid);
        QVERIFY(staged.busy);
        QVERIFY(staged.restartPending);
        QCOMPARE(staged.requested, QStringList{u"zsh"_s});
        QCOMPARE(staged.current, QStringList{u"htop"_s});
        QVERIFY(!staged.update.available);
    }

    void parseCachedUpdate()
    {
        const Ostree::Status base = Ostree::parseStatus(R"({
            "deployments": [{"booted": true, "checksum": "aaa", "base-checksum": "base1"}],
            "cached-update": {
                "checksum": "base2",
                "version": "45.20270101.0",
                "ref-has-new-commit": true,
                "rpm-diff": {
                    "upgraded": [["x", "mesa", ["25.1", "x86_64"], ["25.2", "x86_64"]], ["bad"]],
                    "downgraded": [["x", "libfoo", "2.0", "1.9"]],
                    "added": [["x", "bar", ["1.0", "x86_64"]]],
                    "removed": [["x", "oldpkg"]]
                },
                "advisories": [["FEDORA-1", 1], ["FEDORA-2", 2], ["FEDORA-3", 1], ["broken"]]
            }
        })");
        QVERIFY(base.valid);
        QVERIFY(!base.busy);
        QVERIFY(base.update.available);
        QVERIFY(base.update.newBase);
        QCOMPARE(base.update.version, u"45.20270101.0"_s);
        QCOMPARE(base.update.securityFixes, 2);
        QCOMPARE(base.update.changes.size(), 4);
        QCOMPARE(base.update.changes[0], (Ostree::Change{Ostree::Change::Kind::Upgraded, u"mesa"_s, u"25.1"_s, u"25.2"_s}));
        QCOMPARE(base.update.changes[1], (Ostree::Change{Ostree::Change::Kind::Downgraded, u"libfoo"_s, u"2.0"_s, u"1.9"_s}));
        QCOMPARE(base.update.changes[2], (Ostree::Change{Ostree::Change::Kind::Added, u"bar"_s, {}, u"1.0"_s}));
        QCOMPARE(base.update.changes[3], (Ostree::Change{Ostree::Change::Kind::Removed, u"oldpkg"_s, {}, {}}));

        // Layered-only update (same base commit, only RPM diff).
        const Ostree::Status layered = Ostree::parseStatus(R"({
            "deployments": [{"booted": true, "checksum": "aaa", "base-checksum": "base1"}],
            "cached-update": {
                "checksum": "base1",
                "ref-has-new-commit": false,
                "rpm-diff": {"upgraded": [["x", "htop", "3.4", "3.5"]]}
            }
        })");
        QVERIFY(layered.update.available);
        QVERIFY(!layered.update.newBase);
        QCOMPARE(layered.update.changes.size(), 1);

        // Once staged, the same cached-update is no longer offered.
        const Ostree::Status alreadyStaged = Ostree::parseStatus(R"({
            "deployments": [
                {"booted": false, "checksum": "ccc", "base-checksum": "base2"},
                {"booted": true, "checksum": "aaa", "base-checksum": "base1"}
            ],
            "cached-update": {
                "checksum": "base2",
                "version": "45.20270101.0",
                "ref-has-new-commit": true
            }
        })");
        QVERIFY(alreadyStaged.restartPending);
        QVERIFY(!alreadyStaged.update.available);

        // A staged package change on base1 does not hide an available update to base2.
        const Ostree::Status packageStaged = Ostree::parseStatus(R"({
            "deployments": [
                {"booted": false, "checksum": "ddd", "base-checksum": "base1"},
                {"booted": true, "checksum": "aaa", "base-checksum": "base1"}
            ],
            "cached-update": {
                "checksum": "base2",
                "version": "45.20270101.0",
                "ref-has-new-commit": true
            }
        })");
        QVERIFY(packageStaged.restartPending);
        QVERIFY(packageStaged.update.available);
    }

    void changeArguments()
    {
        QCOMPARE(Ostree::changeArguments({}, {u"a"_s, u"b"_s}), (QStringList{u"uninstall"_s, u"--idempotent"_s, u"--assumeyes"_s, u"a"_s, u"b"_s}));
        QCOMPARE(Ostree::changeArguments({u"zsh"_s}, {u"htop"_s}),
                 (QStringList{u"install"_s, u"--idempotent"_s, u"--assumeyes"_s, u"--uninstall=htop"_s, u"zsh"_s}));
    }

    void checkAndUpgrade()
    {
        Ostree ostree(m_folder.filePath(u"marker"_s), std::chrono::milliseconds(50));
        QTRY_VERIFY(ostree.status().valid);

        // Up to date (exit code 77).
        ostree.checkUpdates();
        QCOMPARE(ostree.activity(), Ostree::Activity::Checking);
        QTRY_COMPARE(ostree.activity(), Ostree::Activity::Idle);
        QVERIFY(ostree.lastCheck().isValid());
        QVERIFY(ostree.checkError().isEmpty());
        QVERIFY(!ostree.status().update.available);

        // Check fails.
        write(u"check-fail"_s, "");
        ostree.checkUpdates();
        QTRY_COMPARE(ostree.activity(), Ostree::Activity::Idle);
        QCOMPARE(ostree.checkError(), u"Network unreachable"_s);
        QFile::remove(m_folder.filePath(u"check-fail"_s));

        // Check finds an update.
        write(u"check-update.json"_s,
              R"({"deployments": [{"booted": true, "checksum": "aaa", "base-checksum": "base1"}],
                  "cached-update": {"checksum": "base2", "version": "45.2", "ref-has-new-commit": true,
                                    "rpm-diff": {"upgraded": [["x", "htop", "3.4", "3.5"]]}}})");
        ostree.checkUpdates();
        QTRY_COMPARE(ostree.activity(), Ostree::Activity::Idle);
        QVERIFY(ostree.checkError().isEmpty());
        QVERIFY(ostree.status().update.available);
        QCOMPARE(ostree.status().update.version, u"45.2"_s);

        // Upgrade fails: reports error and keeps the update available.
        write(u"fail"_s, "");
        QSignalSpy failures(&ostree, &Ostree::failed);
        ostree.upgrade();
        QCOMPARE(ostree.activity(), Ostree::Activity::Upgrading);
        QVERIFY(ostree.isChanging());
        QVERIFY(failures.wait());
        QTRY_COMPARE(ostree.activity(), Ostree::Activity::Idle);
        QVERIFY(failures[0][0].toString().contains(u"Disk full"_s));
        QVERIFY(ostree.status().update.available);
        QFile::remove(m_folder.filePath(u"fail"_s));

        // Cancel during upgrade: does not emit failed.
        write(u"slow"_s, "");
        ostree.upgrade();
        QCOMPARE(ostree.activity(), Ostree::Activity::Upgrading);
        ostree.cancel();
        QTRY_COMPARE(ostree.activity(), Ostree::Activity::Idle);
        QCOMPARE(failures.size(), 1);
        QVERIFY(read(u"calls"_s).contains(u"cancel"_s));
        QFile::remove(m_folder.filePath(u"slow"_s));
        QFile::remove(m_folder.filePath(u"cancelled"_s));

        // Upgrade succeeds: staged deployment replaces pending update.
        write(u"next.json"_s,
              R"({"deployments": [
                      {"booted": false, "checksum": "bbb", "base-checksum": "base2"},
                      {"booted": true, "checksum": "aaa", "base-checksum": "base1"}],
                  "cached-update": {"checksum": "base2", "version": "45.2", "ref-has-new-commit": true}})");
        ostree.upgrade();
        QTRY_COMPARE(ostree.activity(), Ostree::Activity::Idle);
        QVERIFY(ostree.status().restartPending);
        QVERIFY(!ostree.status().update.available);
        QCOMPARE(failures.size(), 1);
    }

    void externalBusyPolling()
    {
        write(u"status.json"_s, R"({"transaction": ["Upgrade", ":1.9"], "deployments": [{"booted": true, "checksum": "aaa"}]})");
        Ostree ostree(m_folder.filePath(u"marker"_s), std::chrono::milliseconds(50));
        QTRY_VERIFY(ostree.isExternalBusy());
        QVERIFY(ostree.isBusy());
        QVERIFY(!ostree.isChanging());

        // Operations cannot collide with an external transaction.
        ostree.checkUpdates();
        ostree.upgrade();
        QCOMPARE(ostree.activity(), Ostree::Activity::Idle);
        QVERIFY(read(u"calls"_s).isEmpty());

        // Once the external transaction finishes, polling picks up the new status automatically.
        write(u"status.json"_s, R"({"deployments": [{"booted": false, "checksum": "bbb"}, {"booted": true, "checksum": "aaa"}]})");
        QTRY_VERIFY(!ostree.isExternalBusy());
        QVERIFY(!ostree.isBusy());
        QVERIFY(ostree.status().restartPending);
    }
};

QTEST_GUILESS_MAIN(OstreeTest)
#include "ostreetest.moc"

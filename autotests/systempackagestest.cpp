#include "systempackages.h"

#include <KLocalizedString>
#include <QCoreApplication>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

/** With programs that take the place of rpm-ostree, rpm and dnf: nothing of the system is touched. */
class SystemPackagesTest : public QObject
{
    Q_OBJECT

    // Not in /tmp, where programs may not be allowed to run.
    QTemporaryDir m_folder{QCoreApplication::applicationDirPath() + "/fakeXXXXXX"_L1};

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
    static QString state(const SystemPackages &system, const QString &name)
    {
        return system.package(name)[u"state"_s].toString();
    }

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setLanguages({u"en"_s});
        qputenv("PATH", QByteArray(m_folder.path().toUtf8() + ":/usr/bin:/bin"));
        qputenv("FAKE", m_folder.path().toUtf8());
        program(u"rpm"_s, "printf 'bash\\nglibc\\n'");
        program(u"dnf"_s,
                "printf 'bash\\t5.3-1\\tfedora\\t9000000\\tThe shell\\n'\n"
                "printf 'zsh\\t5.9-1\\tfedora\\t8000000\\tPowerful shell\\n'\n"
                "printf 'zsh-devel\\t5.9-1\\tfedora\\t80000\\tFor zsh modules\\n'\n"
                "printf 'htop\\t3.4-1\\tupdates\\t400000\\tProcess viewer\\n'\n"
                "printf 'broken line\\n'");
        program(u"rpm-ostree"_s,
                "case $1 in\n"
                "status) cat $FAKE/status.json;;\n"
                "cancel) echo cancel >> $FAKE/calls;;\n"
                "upgrade)\n"
                "  echo \"$@\" > $FAKE/calls\n"
                "  if [ \"$2\" = \"--check\" ]; then\n"
                "    [ -e $FAKE/update.json ] && { cp $FAKE/update.json $FAKE/status.json; exit 0; }\n"
                "    exit 77\n"
                "  fi\n"
                "  echo 'Staging deployment... done'\n"
                "  cp $FAKE/next.json $FAKE/status.json;;\n"
                "*) echo \"$@\" > $FAKE/calls; echo 'Checking out tree... done'; [ -e $FAKE/fail ] && { echo 'error: No space left' >&2; exit 1; };\n"
                "   cp $FAKE/next.json $FAKE/status.json;;\n"
                "esac");
        write(u"marker"_s, "");
    }

    void init()
    {
        write(u"status.json"_s, R"({"deployments": [{"booted": true, "checksum": "aaa", "requested-packages": ["htop"]}]})");
        QFile::remove(m_folder.filePath(u"calls"_s));
        QFile::remove(m_folder.filePath(u"fail"_s));
        QFile::remove(m_folder.filePath(u"update.json"_s));
    }

    void onlyInAnImage()
    {
        QVERIFY(!SystemPackages(m_folder.path(), m_folder.filePath(u"nothing"_s)).isAvailable());
        QVERIFY(SystemPackages(m_folder.path(), m_folder.filePath(u"marker"_s)).isAvailable());
    }

    void chooseAndApply()
    {
        SystemPackages system(m_folder.path(), m_folder.filePath(u"marker"_s));
        system.load();
        QTRY_COMPARE(system.state(), SystemPackages::Ready);
        QTRY_COMPARE(state(system, u"htop"_s), u"added"_s);
        QCOMPARE(state(system, u"bash"_s), u"base"_s);
        QCOMPARE(state(system, u"zsh"_s), u"none"_s);
        QCOMPARE(system.search(u"zsh"_s), (QStringList{u"zsh"_s, u"zsh-devel"_s}));
        QCOMPARE(system.search(u"zsh"_s, 1).size(), 1);
        QVERIFY(system.search(u" "_s).isEmpty());

        system.choose(u"zsh"_s);
        system.choose(u"zsh"_s);
        system.choose(u"--reboot"_s); // not a name
        system.chooseRemoval(u"bash"_s); // it was not added
        QCOMPARE(system.toInstall(), QStringList{u"zsh"_s});
        QVERIFY(system.toRemove().isEmpty());
        system.chooseRemoval(u"zsh"_s); // takes it back
        QVERIFY(system.toInstall().isEmpty());
        system.choose(u"zsh"_s);
        system.chooseRemoval(u"htop"_s);
        QCOMPARE(state(system, u"zsh"_s), u"chosen"_s);
        QCOMPARE(state(system, u"htop"_s), u"removing"_s);

        // It fails, and nothing that was chosen is lost.
        write(u"fail"_s, "");
        QSignalSpy failures(&system, &SystemPackages::failed);
        system.apply();
        QVERIFY(system.isApplying());
        QVERIFY(system.isWorking());
        QVERIFY(failures.wait());
        QTRY_VERIFY(!system.isWorking());
        QVERIFY(failures[0][0].toString().contains(u"No space left"_s));
        QCOMPARE(system.toInstall(), QStringList{u"zsh"_s});
        QVERIFY(!system.isRestartPending());

        QFile::remove(m_folder.filePath(u"fail"_s));
        write(u"next.json"_s, R"({"deployments": [{"booted": false, "requested-packages": ["zsh"]}, {"booted": true, "requested-packages": ["htop"]}]})");
        system.apply();
        QTRY_VERIFY(system.isRestartPending());
        QTRY_VERIFY(!system.isWorking());
        QCOMPARE(read(u"calls"_s), u"install --idempotent --assumeyes --uninstall=htop zsh"_s);
        QVERIFY(system.toInstall().isEmpty());
        QCOMPARE(state(system, u"zsh"_s), u"adding"_s);
        QCOMPARE(state(system, u"htop"_s), u"none"_s);
    }

    void checkAndUpgrade()
    {
        SystemPackages system(m_folder.path(), m_folder.filePath(u"marker"_s));
        QTRY_VERIFY(!system.isBusy());
        QVERIFY(system.update().isEmpty());

        write(u"update.json"_s, R"({
            "deployments": [{"booted": true, "checksum": "aaa", "base-checksum": "base1", "requested-packages": ["htop"]}],
            "cached-update": {
                "checksum": "base1",
                "ref-has-new-commit": false,
                "rpm-diff": {
                    "upgraded": [["x", "htop", "3.4-1", "3.5-1"]],
                    "added": [["x", "extra", "1.0"]],
                    "removed": [["x", "legacy"]]
                },
                "advisories": [["FEDORA-1", 1]]
            }
        })");
        system.checkUpdates();
        QVERIFY(system.isCheckingUpdates());
        QTRY_VERIFY(!system.isCheckingUpdates());
        QVERIFY(!system.lastUpdateCheck().isEmpty());

        const QVariantMap update = system.update();
        QVERIFY(update[u"available"_s].toBool());
        QCOMPARE(update[u"title"_s].toString(), u"Packages added to the system"_s);
        QCOMPARE(update[u"detail"_s].toString(), u"3 packages  ·  1 security fix"_s);
        QCOMPARE(update[u"changes"_s].toStringList(), (QStringList{u"htop  3.4-1 → 3.5-1"_s, u"extra  1.0 (new)"_s, u"legacy (removed)"_s}));

        write(u"next.json"_s, R"({
            "deployments": [
                {"booted": false, "checksum": "bbb", "base-checksum": "base1", "requested-packages": ["htop"]},
                {"booted": true, "checksum": "aaa", "base-checksum": "base1", "requested-packages": ["htop"]}
            ],
            "cached-update": {"checksum": "base1", "ref-has-new-commit": false, "rpm-diff": {"upgraded": [["x", "htop", "3.4-1", "3.5-1"]]}}
        })");
        system.upgrade();
        QVERIFY(system.isUpgrading());
        QVERIFY(system.isWorking());
        QTRY_VERIFY(!system.isWorking());
        QCOMPARE(read(u"calls"_s), u"upgrade"_s);
        QVERIFY(system.isRestartPending());
        QVERIFY(system.update().isEmpty());
    }

    void withoutNetwork()
    {
        program(u"dnf"_s, "echo 'Cannot download the lists' >&2; exit 1");
        SystemPackages system(m_folder.path(), m_folder.filePath(u"marker"_s));
        system.load();
        QTRY_COMPARE(system.state(), SystemPackages::Failed);
        QCOMPARE(system.error(), u"Cannot download the lists"_s);
        QTRY_COMPARE(system.added().size(), 1); // what was already there can still be removed
    }
};

QTEST_GUILESS_MAIN(SystemPackagesTest)
#include "systempackagestest.moc"

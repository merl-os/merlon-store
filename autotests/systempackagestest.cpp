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
                "*) echo \"$@\" > $FAKE/calls; echo 'Checking out tree... done'; [ -e $FAKE/fail ] && { echo 'error: No space left' >&2; exit 1; };\n"
                "   cp $FAKE/next.json $FAKE/status.json;;\n"
                "esac");
        write(u"marker"_s, "");
    }

    void init()
    {
        write(u"status.json"_s, R"({"deployments": [{"booted": true, "requested-packages": ["htop"]}]})");
        QFile::remove(m_folder.filePath(u"calls"_s));
        QFile::remove(m_folder.filePath(u"fail"_s));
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
        QVERIFY(failures.wait());
        QVERIFY(failures[0][0].toString().contains(u"No space left"_s));
        QCOMPARE(system.toInstall(), QStringList{u"zsh"_s});
        QVERIFY(!system.isRestartPending());

        QFile::remove(m_folder.filePath(u"fail"_s));
        write(u"next.json"_s, R"({"deployments": [{"booted": false, "requested-packages": ["zsh"]}, {"booted": true, "requested-packages": ["htop"]}]})");
        system.apply();
        QTRY_VERIFY(system.isRestartPending());
        QCOMPARE(read(u"calls"_s), u"install --idempotent --assumeyes --uninstall=htop zsh"_s);
        QVERIFY(system.toInstall().isEmpty());
        QCOMPARE(state(system, u"zsh"_s), u"adding"_s);
        QCOMPARE(state(system, u"htop"_s), u"none"_s);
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

    void arguments()
    {
        QCOMPARE(SystemPackages::applyArguments({}, {u"a"_s, u"b"_s}), (QStringList{u"uninstall"_s, u"--idempotent"_s, u"--assumeyes"_s, u"a"_s, u"b"_s}));
        QVERIFY(!SystemPackages::parseStatus("nonsense").valid);
    }
};

QTEST_GUILESS_MAIN(SystemPackagesTest)
#include "systempackagestest.moc"

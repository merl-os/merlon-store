#pragma once

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

/**
 * A Flatpak repository in a folder, with a runtime and whatever applications the test asks for, and an account and a
 * computer that have nothing installed. No network, a key of its own, and nothing of the real ones is touched.
 */
class FakeRepository
{
public:
    /** Before the first use of Flatpak in the process. */
    static void isolate(const QTemporaryDir &folder)
    {
        qputenv("FLATPAK_USER_DIR", folder.filePath(QStringLiteral("user")).toUtf8());
        qputenv("FLATPAK_SYSTEM_DIR", folder.filePath(QStringLiteral("system")).toUtf8());
        // They update the caches of the desktop, and need a sandbox that is not there while a package is built.
        QDir().mkpath(folder.filePath(QStringLiteral("triggers")));
        qputenv("FLATPAK_TRIGGERSDIR", folder.filePath(QStringLiteral("triggers")).toUtf8());
    }

    explicit FakeRepository(const QString &folder)
        : m_folder(folder)
        , m_keys(folder + QLatin1String("/keys"))
    {
    }
    ~FakeRepository()
    {
        if (!m_key.isEmpty()) {
            run({QStringLiteral("--homedir"), m_keys, QStringLiteral("--kill"), QStringLiteral("all")}, QStringLiteral("gpgconf"));
        }
    }
    Q_DISABLE_COPY_MOVE(FakeRepository)

    static bool isPossible()
    {
        return !QStandardPaths::findExecutable(QStringLiteral("flatpak")).isEmpty() && !QStandardPaths::findExecutable(QStringLiteral("gpg")).isEmpty();
    }

    QString path() const
    {
        return m_folder + QLatin1String("/repository");
    }

    /** The first thing: it also makes the key, because Flatpak does not install what is not signed. */
    bool addRuntime()
    {
        QDir().mkpath(m_keys);
        QFile::setPermissions(m_keys, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        const QString file = m_folder + QLatin1String("/key");
        const QStringList gpg{QStringLiteral("--homedir"), m_keys, QStringLiteral("--batch"), QStringLiteral("--passphrase"), QString()};
        if (!run(gpg + QStringList{QStringLiteral("--quick-gen-key"), QStringLiteral("tests"), QStringLiteral("ed25519"), QStringLiteral("sign")},
                 QStringLiteral("gpg"))
            || !run(gpg + QStringList{QStringLiteral("--output"), file, QStringLiteral("--export")}, QStringLiteral("gpg"))) {
            return false;
        }
        QFile key(file);
        m_key = key.open(QIODevice::ReadOnly) ? key.readAll().toBase64() : QByteArray();
        return !m_key.isEmpty() && write(QStringLiteral("runtime/metadata"), "[Runtime]\nname=org.test.Platform\nruntime=org.test.Platform/" + arch() + "/1\n")
            && write(QStringLiteral("runtime/files/lib/something"), QByteArray(200000, 'r')) && write(QStringLiteral("runtime/files/manifest"), "")
            && run({QStringLiteral("build-export"),
                    signature(),
                    home(),
                    QStringLiteral("--runtime"),
                    QStringLiteral("--files=files"),
                    path(),
                    m_folder + QLatin1String("/runtime"),
                    QStringLiteral("1")});
    }

    bool updateRuntime(const QByteArray &marker)
    {
        return write(QStringLiteral("runtime/files/manifest"), marker)
            && run({QStringLiteral("build-export"),
                    signature(),
                    home(),
                    QStringLiteral("--runtime"),
                    QStringLiteral("--files=files"),
                    path(),
                    m_folder + QLatin1String("/runtime"),
                    QStringLiteral("1")});
    }

    /** Or a new version of it, if it is already there. */
    bool addApp(const QString &id, const QString &name, const QByteArray &version)
    {
        const QString app = QLatin1String("app-") + id;
        const QByteArray name8 = name.toUtf8();
        const QByteArray id8 = id.toUtf8();
        const QByteArray component = "<component type=\"desktop-application\"><id>" + id8 + "</id><name>" + name8 + "</name><summary>For the tests</summary>"
            "<description><p>Long text.</p></description><categories><category>Office</category></categories>"
            "<bundle type=\"flatpak\">app/" + id8 + "/" + arch() + "/stable</bundle>"
            "<releases><release version=\"" + version + "\" timestamp=\"1700000000\"/></releases></component>";
        const QString xmls = app + QLatin1String("/files/share/app-info/xmls/") + id;
        return write(app + QLatin1String("/metadata"),
                     "[Application]\nname=" + id8 + "\nruntime=org.test.Platform/" + arch() + "/1\nsdk=org.test.Platform/" + arch()
                         + "/1\ncommand=true\n\n[Context]\nshared=network;\n")
            && write(app + QLatin1String("/files/bin/true"), "#!/bin/sh\n# " + version + "\n")
            && write(app + QLatin1String("/export/share/metainfo/") + id + QLatin1String(".metainfo.xml"), component)
            && write(app + QLatin1String("/files/share/metainfo/") + id + QLatin1String(".metainfo.xml"), component)
            && write(xmls + QLatin1String(".xml"), "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<components version=\"0.8\">" + component + "</components>")
            && (QFile::remove(m_folder + u'/' + xmls + QLatin1String(".xml.gz")),
                run({QStringLiteral("-9"), m_folder + u'/' + xmls + QLatin1String(".xml")}, QStringLiteral("gzip")))
            && run({QStringLiteral("build-export"),
                    signature(),
                    home(),
                    QStringLiteral("--disable-sandbox"),
                    path(),
                    m_folder + u'/' + app,
                    QStringLiteral("stable")});
    }

    bool publish()
    {
        return run({QStringLiteral("build-update-repo"), signature(), home(), path()});
    }

    /** What a .flatpakrepo file of this repository says. @return its path */
    QString remoteFile(const QString &name, const QString &title)
    {
        const QString file = name + QLatin1String(".flatpakrepo");
        return write(file, "[Flatpak Repo]\nTitle=" + title.toUtf8() + "\nUrl=file://" + path().toUtf8() + "\nGPGKey=" + m_key + "\n") ? m_folder + u'/' + file
                                                                                                                                       : QString();
    }

    static QByteArray arch()
    {
        return QSysInfo::currentCpuArchitecture() == QLatin1String("arm64") ? "aarch64" : QSysInfo::currentCpuArchitecture().toUtf8();
    }

private:
    QString signature() const
    {
        // GnuPG names a file after it.
        const QStringList files = QDir(m_keys + QLatin1String("/openpgp-revocs.d")).entryList(QDir::Files);
        return QLatin1String("--gpg-sign=") + files.value(0).section(u'.', 0, 0);
    }
    QString home() const
    {
        return QLatin1String("--gpg-homedir=") + m_keys;
    }
    bool write(const QString &name, const QByteArray &contents) const
    {
        const QString file = m_folder + u'/' + name;
        QDir().mkpath(QFileInfo(file).path());
        QFile out(file);
        return out.open(QIODevice::WriteOnly) && out.write(contents) == contents.size()
            && (!name.contains(QLatin1String("/bin/")) || out.setPermissions(out.permissions() | QFile::ExeOwner));
    }

    static bool run(const QStringList &arguments, const QString &program = QStringLiteral("flatpak"))
    {
        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(program, arguments);
        if (process.waitForFinished() && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0) {
            return true;
        }
        qWarning("%s: %s", qPrintable(program + u' ' + arguments.join(u' ')), process.readAll().constData());
        return false;
    }

    const QString m_folder;
    const QString m_keys;
    QByteArray m_key;
};

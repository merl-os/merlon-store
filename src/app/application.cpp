#include "application.h"

#include "captionglyph.h"
#include "windowframe.h"

#include <KLocalizedQmlContext>
#include <QDir>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace
{
constexpr qint64 s_pictures = 200 * 1024 * 1024;

/** Keeps the pictures that have been downloaded: they hardly ever change. */
class Network : public QQmlNetworkAccessManagerFactory
{
public:
    Network(const QString &folder, Connection &connection)
        : m_folder(folder)
        , m_connection(connection)
    {
    }

    QNetworkAccessManager *create(QObject *parent) override
    {
        auto manager = new QNetworkAccessManager(parent);
        auto cache = new QNetworkDiskCache(manager);
        cache->setCacheDirectory(m_folder);
        cache->setMaximumCacheSize(s_pictures);
        manager->setCache(cache);
        manager->setTransferTimeout(30000);
        m_connection.watch(manager);
        return manager;
    }

private:
    const QString m_folder;
    Connection &m_connection;
};
}

Application::Application(QObject *parent)
    : QObject(parent)
    , m_cache(QStandardPaths::writableLocation(QStandardPaths::CacheLocation))
    , m_network(std::make_unique<Network>(m_cache + "/pictures"_L1, m_connection))
    , m_catalog(m_cache)
    , m_curated(m_cache)
    , m_system(m_cache)
{
    constexpr auto uri = "org.appstore.core";
    qmlRegisterSingletonInstance(uri, 1, 0, "Settings", &m_settings);
    qmlRegisterSingletonInstance(uri, 1, 0, "Appearance", &m_appearance);
    qmlRegisterSingletonInstance(uri, 1, 0, "Catalog", &m_catalog);
    qmlRegisterSingletonInstance(uri, 1, 0, "Connection", &m_connection);
    qmlRegisterSingletonInstance(uri, 1, 0, "Curated", &m_curated);
    qmlRegisterSingletonInstance(uri, 1, 0, "Library", &m_library);
    qmlRegisterSingletonInstance(uri, 1, 0, "SystemPackages", &m_system);
    qmlRegisterType<AppList>(uri, 1, 0, "AppList");
    qmlRegisterType<CaptionGlyph>(uri, 1, 0, "CaptionGlyph");
    qmlRegisterType<WindowFrame>(uri, 1, 0, "WindowFrame");
    KLocalization::setupLocalizedContext(&m_engine);
    m_engine.setNetworkAccessManagerFactory(m_network.get());

    connect(&m_library, &Library::remotesListed, &m_catalog, &Catalog::setRemotes);
    m_connection.watch(m_curated.network());
    connect(&m_connection, &Connection::attemptChanged, &m_curated, &Curated::load);
    connect(&m_connection, &Connection::attemptChanged, &m_library, &Library::checkAgain);
    connect(&m_system, &SystemPackages::failed, &m_library, &Library::failed);
}

Application::~Application() = default;

bool Application::load()
{
    m_curated.load();
    m_engine.loadFromModule("org.appstore.ui", "Main");
    if (m_engine.rootObjects().isEmpty()) {
        return false;
    }
    m_library.start(remoteFiles());
    return true;
}

QStringList Application::remoteFiles()
{
    QStringList files;
    for (const QString &name : {u"flathub"_s, u"flatpark"_s}) {
        const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, "appstore/remotes/"_L1 + name + ".flatpakrepo"_L1);
        const QString build = QCoreApplication::applicationDirPath() + "/../../data/remotes/"_L1 + name + ".flatpakrepo"_L1;
        files.append(file.isEmpty() ? build : file);
    }
    return files;
}

QQuickWindow *Application::window() const
{
    return m_engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(m_engine.rootObjects().constFirst());
}

void Application::show(const QString &page)
{
    QQuickWindow *window = this->window();
    if (!page.isEmpty()) {
        QMetaObject::invokeMethod(window, "open", Q_ARG(QString, page));
    }
    QMetaObject::invokeMethod(window, "bring");
}

QString Application::page(const QString &argument)
{
    static const QRegularExpression id(u"^[A-Za-z_][A-Za-z0-9_-]*(\\.[A-Za-z0-9_-]+)+$"_s);
    const auto app = [](QString name) {
        for (const auto end : {".flatpakref"_L1, ".desktop"_L1}) {
            if (name.endsWith(end)) {
                name.chop(end.size());
            }
        }
        return id.match(name).hasMatch() ? "app/"_L1 + name : QString();
    };
    if (argument.startsWith("appstore:"_L1)) {
        const QString page = argument.mid(9);
        return page.startsWith("app/"_L1) ? app(page.mid(4)) : page;
    }
    if (argument.startsWith("appstream:"_L1)) {
        QString name = argument.mid(10);
        while (name.startsWith(u'/')) {
            name.remove(0, 1);
        }
        return app(name);
    }
    // The "Install" buttons of flathub.org. Only the name is taken: what is installed is what the catalogue says.
    if (argument.startsWith("flatpak+https:"_L1)) {
        return app(QUrl(argument.mid(8)).fileName());
    }
    if (argument.endsWith(".flatpakref"_L1)) {
        const QString path = argument.startsWith("file:"_L1) ? QUrl(argument).toLocalFile() : argument;
        if (QFile file(path); file.open(QIODevice::ReadOnly)) {
            static const QRegularExpression name(u"^Name=(.*)$"_s, QRegularExpression::MultilineOption);
            return app(name.match(QString::fromUtf8(file.read(65536))).captured(1).trimmed());
        }
        return {};
    }
    return argument;
}

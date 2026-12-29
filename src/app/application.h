#pragma once

#include "appearance.h"
#include "applist.h"
#include "catalog.h"
#include "connection.h"
#include "curated.h"
#include "library.h"
#include "settings.h"
#include "systempackages.h"

#include <QQmlApplicationEngine>
#include <QQmlNetworkAccessManagerFactory>

class QQuickWindow;

/** Puts the pieces together. Everything but the command line, so that the tests can use it too. */
class Application : public QObject
{
    Q_OBJECT
public:
    explicit Application(QObject *parent = nullptr);
    ~Application() override;

    /** @return false if the interface could not be loaded */
    bool load();
    QQuickWindow *window() const;
    /** Opens it, or brings it to the front, on this page if it is not empty. @see page() */
    void show(const QString &page = {});

    /** What an address such as "appstream:org.kde.kate" or a .flatpakref file asks for: "app/org.kde.kate". */
    static QString page(const QString &argument);
    /** The .flatpakrepo files of the remotes that every account has, wherever the program is installed. */
    static QStringList remoteFiles();

private:
    const QString m_cache;
    Connection m_connection;
    std::unique_ptr<QQmlNetworkAccessManagerFactory> m_network;
    Settings m_settings;
    Appearance m_appearance;
    Catalog m_catalog;
    Curated m_curated;
    Library m_library;
    SystemPackages m_system;
    QQmlApplicationEngine m_engine;
};

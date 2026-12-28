#pragma once

#include <QColor>
#include <QDataStream>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

/** An application of a catalogue, with what its page says. */
struct App {
    struct Screenshot {
        QString thumbnail;
        QString image;
        QString caption;
        int width = 0;
        int height = 0;
        bool operator==(const Screenshot &) const = default;
    };
    struct Release {
        QString version;
        QDateTime date;
        QString notes; ///< in simple HTML
        bool operator==(const Release &) const = default;
    };

    QString id;
    QString name;
    QString summary;
    QString description; ///< in simple HTML
    QString developer;
    QString license;
    QString icon; ///< a file or an address
    QStringList categories; ///< those of freedesktop.org
    QStringList keywords;
    QList<Screenshot> screenshots;
    QList<Release> releases; ///< newest first, and only a few
    QHash<QString, QString> urls; ///< by type: homepage, bugtracker...
    QColor lightColor; ///< the one that its developer chose to go behind it
    QColor darkColor;
    QString remote; ///< of Flatpak; empty in the packages of the system
    QString ref; ///< app/org.kde.kate/x86_64/stable
    QString package; ///< RPM
    bool verified = false; ///< its developer has proved to Flathub that it is theirs
    bool desktop = true; ///< and not a console program or an add-on

    bool isGame() const
    {
        return categories.contains(QLatin1String("Game"));
    }
    bool operator==(const App &) const = default;
};

QDataStream &operator<<(QDataStream &stream, const App &app);
QDataStream &operator>>(QDataStream &stream, App &app);

#include "appstream.h"

#include <KCompressionDevice>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QXmlStreamReader>

using namespace Qt::StringLiterals;

namespace
{
/** Changes with what App keeps. */
constexpr quint32 s_cacheFormat = 1;
constexpr int s_releases = 3;

class Reader
{
public:
    Reader(const QByteArray &xml, const AppStream::Source &source, const QStringList &languages)
        : m_xml(xml)
        , m_source(source)
        , m_languages(languages)
    {
    }

    QList<App> read()
    {
        QList<App> apps;
        if (!m_xml.readNextStartElement()) {
            return apps;
        }
        while (m_xml.readNextStartElement()) {
            if (m_xml.name() == "component"_L1) {
                App app;
                if (component(app)) {
                    apps.append(std::move(app));
                }
            } else {
                m_xml.skipCurrentElement();
            }
        }
        return apps;
    }

private:
    /** How good the language of this element is: 0 is the best, and -1 one that nobody asked for. */
    int rank() const
    {
        const QStringView language = m_xml.attributes().value("xml:lang"_L1);
        if (language.isEmpty()) {
            return int(m_languages.size());
        }
        return int(m_languages.indexOf(language));
    }

    /** Keeps the text of this element if its language is better than the one there was. */
    void text(QString &into, int &best)
    {
        const int now = rank();
        if (now < 0 || now >= best) {
            m_xml.skipCurrentElement();
            return;
        }
        best = now;
        into = m_xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
    }

    static constexpr int s_none = 1000;

    /** Paragraphs and lists. The language can be that of the whole or that of each paragraph. */
    QString markup()
    {
        // By language, because each paragraph may come in all of them, one after the other.
        QHash<int, QString> texts;
        const auto item = [&](QLatin1StringView tag) {
            const int language = rank();
            if (language < 0) {
                m_xml.skipCurrentElement();
                return;
            }
            texts[language] += '<'_L1 + tag + '>'_L1 + inlineText() + "</"_L1 + tag + '>'_L1;
        };
        while (m_xml.readNextStartElement()) {
            if (m_xml.name() == "p"_L1) {
                item("p"_L1);
            } else if (m_xml.name() == "ul"_L1 || m_xml.name() == "ol"_L1) {
                const QString tag = m_xml.name().toString();
                for (int language = 0; language <= m_languages.size(); ++language) {
                    texts[language] += '<'_L1 + tag + '>'_L1;
                }
                while (m_xml.readNextStartElement()) {
                    if (m_xml.name() == "li"_L1) {
                        item("li"_L1);
                    } else {
                        m_xml.skipCurrentElement();
                    }
                }
                for (int language = 0; language <= m_languages.size(); ++language) {
                    texts[language] += "</"_L1 + tag + '>'_L1;
                }
            } else {
                m_xml.skipCurrentElement();
            }
        }
        for (int language = 0; language <= m_languages.size(); ++language) {
            if (const QString text = texts.value(language); text.contains("<p>"_L1) || text.contains("<li>"_L1)) {
                return text;
            }
        }
        return {};
    }

    /** What is inside a paragraph, which is from outside: nothing but its text goes through. */
    QString inlineText()
    {
        return m_xml.readElementText(QXmlStreamReader::IncludeChildElements).simplified().toHtmlEscaped();
    }

    void description(QString &into, int &best)
    {
        const int now = rank();
        if (now < 0 || now >= best) {
            m_xml.skipCurrentElement();
            return;
        }
        if (const QString text = markup(); !text.isEmpty()) {
            into = text;
            best = now;
        }
    }

    void screenshot(App &app)
    {
        App::Screenshot shot;
        const bool first = m_xml.attributes().value("type"_L1) == "default"_L1 && !m_mainShot;
        int caption = s_none;
        int thumbnailWidth = 0;
        while (m_xml.readNextStartElement()) {
            if (m_xml.name() == "caption"_L1) {
                text(shot.caption, caption);
                continue;
            }
            if (m_xml.name() != "image"_L1) {
                m_xml.skipCurrentElement(); // videos
                continue;
            }
            const QXmlStreamAttributes attributes = m_xml.attributes();
            const int width = attributes.value("width"_L1).toInt();
            const bool source = attributes.value("type"_L1) == "source"_L1;
            const int height = attributes.value("height"_L1).toInt();
            const QString address = m_xml.readElementText().trimmed();
            if (!address.startsWith("https://"_L1)) {
                continue;
            }
            if (source) {
                shot.image = address;
                shot.width = width;
                shot.height = height;
            } else if (width > thumbnailWidth && width <= 800) {
                // Large enough for the strip of the page, even with a scale of 1.5.
                thumbnailWidth = width;
                shot.thumbnail = address;
                if (!shot.width) {
                    shot.width = width;
                    shot.height = height;
                }
            }
        }
        if (shot.image.isEmpty()) {
            shot.image = shot.thumbnail;
        }
        if (shot.thumbnail.isEmpty()) {
            shot.thumbnail = shot.image;
        }
        if (shot.image.isEmpty()) {
            return;
        }
        if (first) {
            m_mainShot = true;
            app.screenshots.prepend(shot);
        } else {
            app.screenshots.append(shot);
        }
    }

    void release(App &app)
    {
        const QXmlStreamAttributes attributes = m_xml.attributes();
        if (app.releases.size() >= s_releases || attributes.value("type"_L1) == "development"_L1) {
            m_xml.skipCurrentElement();
            return;
        }
        App::Release release;
        release.version = attributes.value("version"_L1).toString();
        if (const qint64 time = attributes.value("timestamp"_L1).toLongLong()) {
            release.date = QDateTime::fromSecsSinceEpoch(time);
        } else {
            release.date = QDateTime::fromString(attributes.value("date"_L1).toString(), Qt::ISODate);
        }
        int notes = s_none;
        while (m_xml.readNextStartElement()) {
            if (m_xml.name() == "description"_L1) {
                description(release.notes, notes);
            } else {
                m_xml.skipCurrentElement();
            }
        }
        app.releases.append(release);
    }

    void icon(App &app)
    {
        const QXmlStreamAttributes attributes = m_xml.attributes();
        const QStringView type = attributes.value("type"_L1);
        const int size = attributes.value("width"_L1).toInt() * std::max(1, attributes.value("scale"_L1).toInt());
        const bool doubled = attributes.value("scale"_L1).toInt() > 1;
        const QString value = m_xml.readElementText().trimmed();
        if (type == "cached"_L1 && !doubled && size > m_iconSize && size >= 64 && !value.contains('/'_L1)) {
            const QString file = u"%1/%2x%2/%3"_s.arg(m_source.icons).arg(size).arg(value);
            if (QFileInfo::exists(file)) {
                m_iconSize = size;
                app.icon = file;
            }
        } else if (type == "remote"_L1 && m_iconSize == 0 && size == 128 && value.startsWith("https://"_L1)) {
            app.icon = value;
        }
    }

    bool component(App &app)
    {
        const QString type = m_xml.attributes().value("type"_L1).toString();
        static const QStringList wanted{u"desktop"_s, u"desktop-application"_s, u"console-application"_s, u"web-application"_s};
        if (!wanted.contains(type)) {
            m_xml.skipCurrentElement();
            return false;
        }
        app.remote = m_source.remote;
        app.desktop = type != "console-application"_L1;
        m_mainShot = false;
        m_iconSize = 0;
        int name = s_none, summary = s_none, developer = s_none, details = s_none;
        while (m_xml.readNextStartElement()) {
            const QString tag = m_xml.name().toString();
            if (tag == "id"_L1) {
                app.id = m_xml.readElementText().trimmed();
            } else if (tag == "name"_L1) {
                text(app.name, name);
            } else if (tag == "summary"_L1) {
                text(app.summary, summary);
            } else if (tag == "description"_L1) {
                description(app.description, details);
            } else if (tag == "developer_name"_L1) {
                text(app.developer, developer);
            } else if (tag == "developer"_L1) {
                while (m_xml.readNextStartElement()) {
                    if (m_xml.name() == "name"_L1) {
                        text(app.developer, developer);
                    } else {
                        m_xml.skipCurrentElement();
                    }
                }
            } else if (tag == "project_license"_L1) {
                app.license = m_xml.readElementText().trimmed();
            } else if (tag == "pkgname"_L1) {
                app.package = m_xml.readElementText().trimmed();
            } else if (tag == "bundle"_L1) {
                app.ref = m_xml.readElementText().trimmed();
            } else if (tag == "icon"_L1) {
                icon(app);
            } else if (tag == "url"_L1) {
                const QString kind = m_xml.attributes().value("type"_L1).toString();
                const QString address = m_xml.readElementText().trimmed();
                // They are opened with a click: nothing but pages.
                if (address.startsWith("https://"_L1) || address.startsWith("http://"_L1)) {
                    app.urls.insert(kind, address);
                }
            } else if (tag == "categories"_L1) {
                while (m_xml.readNextStartElement()) {
                    app.categories.append(m_xml.readElementText().trimmed());
                }
            } else if (tag == "keywords"_L1) {
                while (m_xml.readNextStartElement()) {
                    if (rank() >= 0) {
                        app.keywords.append(m_xml.readElementText().trimmed());
                    } else {
                        m_xml.skipCurrentElement();
                    }
                }
            } else if (tag == "screenshots"_L1) {
                while (m_xml.readNextStartElement()) {
                    screenshot(app);
                }
            } else if (tag == "releases"_L1) {
                while (m_xml.readNextStartElement()) {
                    release(app);
                }
            } else if (tag == "branding"_L1) {
                while (m_xml.readNextStartElement()) {
                    const QString scheme = m_xml.attributes().value("scheme_preference"_L1).toString();
                    const QColor color = QColor::fromString(m_xml.readElementText().trimmed());
                    if (scheme != "dark"_L1) {
                        app.lightColor = color;
                    }
                    if (scheme != "light"_L1) {
                        app.darkColor = color;
                    }
                }
            } else if (tag == "custom"_L1 || tag == "metadata"_L1) {
                while (m_xml.readNextStartElement()) {
                    const bool verified = m_xml.attributes().value("key"_L1) == "flathub::verification::verified"_L1;
                    const QString value = m_xml.readElementText();
                    if (verified && m_source.remote == "flathub"_L1) {
                        app.verified = value == "true"_L1;
                    }
                }
            } else {
                m_xml.skipCurrentElement();
            }
        }
        // Old ones end in .desktop, which is not part of the name that Flatpak uses.
        if (const QString id = app.ref.section(u'/', 1, 1); !id.isEmpty()) {
            app.id = id;
        }
        const bool flatpak = !m_source.remote.isEmpty();
        return !app.id.isEmpty() && !app.name.isEmpty() && (flatpak ? app.ref.startsWith("app/"_L1) : !app.package.isEmpty());
    }

    QXmlStreamReader m_xml;
    const AppStream::Source m_source;
    const QStringList m_languages;
    bool m_mainShot = false;
    int m_iconSize = 0;
};
}

QList<App> AppStream::parse(const QByteArray &xml, const Source &source, const QStringList &languages)
{
    return Reader(xml, source, languages).read();
}

QList<App> AppStream::load(const Source &source, const QStringList &languages, const QString &cache)
{
    const QFileInfo info(source.file);
    if (!info.exists()) {
        return {};
    }
    const QByteArray which = (source.file + '\n'_L1 + source.icons + '\n'_L1 + source.remote + '\n'_L1 + languages.join(u',')).toUtf8();
    const QString kept = cache + "/catalogue-"_L1 + QString::fromLatin1(QCryptographicHash::hash(which, QCryptographicHash::Sha256).toHex().left(16));
    // Flatpak and RPM give their files the time when they were made, or none: the size and the real path help.
    const QString stamp = u"%1 %2 %3"_s.arg(info.canonicalFilePath()).arg(info.size()).arg(info.lastModified().toMSecsSinceEpoch());

    if (QFile file(kept); file.open(QIODevice::ReadOnly)) {
        QDataStream stream(&file);
        stream.setVersion(QDataStream::Qt_6_8);
        quint32 format = 0;
        QString keptStamp;
        stream >> format;
        if (format == s_cacheFormat) {
            stream >> keptStamp;
            if (keptStamp == stamp) {
                QList<App> apps;
                stream >> apps;
                if (stream.status() == QDataStream::Ok) {
                    return apps;
                }
            }
        }
    }

    KCompressionDevice file(source.file);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QList<App> apps = parse(file.readAll(), source, languages);
    if (!apps.isEmpty()) {
        QDir().mkpath(cache);
        if (QSaveFile out(kept); out.open(QIODevice::WriteOnly)) {
            QDataStream stream(&out);
            stream.setVersion(QDataStream::Qt_6_8);
            stream << s_cacheFormat << stamp << apps;
            out.commit();
        }
    }
    return apps;
}

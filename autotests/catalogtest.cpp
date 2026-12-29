#include "catalog.h"
#include "applist.h"
#include "curated.h"

#include <KCompressionDevice>
#include <KLocalizedString>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace
{
const QByteArray s_xml = R"(<?xml version="1.0" encoding="UTF-8"?>
<components version="0.8" origin="flatpak">
  <component type="desktop-application">
    <id>org.test.Writer.desktop</id>
    <bundle type="flatpak">app/org.test.Writer/x86_64/stable</bundle>
    <name>Writer</name>
    <name xml:lang="de">Schreiber</name>
    <name xml:lang="es">Escritor</name>
    <summary>Write documents</summary>
    <summary xml:lang="es">Escriba documentos</summary>
    <developer id="org.test"><name>The Testers</name></developer>
    <description>
      <p>Hello &lt;b&gt;world&lt;/b&gt; <em>now</em>.</p>
      <ul><li>One</li></ul>
      <p xml:lang="es">Hola.</p>
    </description>
    <categories><category>Office</category></categories>
    <keywords><keyword>letters</keyword><keyword xml:lang="fr">lettres</keyword></keywords>
    <url type="homepage">https://test.org</url>
    <url type="help">javascript:alert(1)</url>
    <url type="bugtracker">file:///etc/passwd</url>
    <screenshots>
      <screenshot type="default">
        <image type="source" width="1600" height="900">https://test.org/one.png</image>
        <image type="thumbnail" width="624" height="351">https://test.org/one-624.png</image>
      </screenshot>
      <screenshot><image type="source" width="10" height="10">file:///etc/passwd</image></screenshot>
    </screenshots>
    <releases>
      <release version="2.0" timestamp="1700000000"><description><p>Better.</p></description></release>
      <release version="1.0" timestamp="1600000000"/>
    </releases>
    <branding><color type="primary" scheme_preference="light">#ff0000</color></branding>
    <metadata><value key="flathub::verification::verified">true</value></metadata>
  </component>
  <component type="addon">
    <id>org.test.Writer.Addon</id><name>Addon</name>
    <bundle type="flatpak">runtime/org.test.Writer.Addon/x86_64/stable</bundle>
  </component>
  <component type="desktop-application"><id>org.test.Nameless</id><bundle type="flatpak">app/org.test.Nameless/x86_64/stable</bundle></component>
</components>)";

App app(const QString &id, const QString &name, const QStringList &categories, const QString &remote = u"flathub"_s)
{
    App result;
    result.id = id;
    result.name = name;
    result.summary = "About "_L1 + name;
    result.categories = categories;
    result.remote = remote;
    result.ref = "app/"_L1 + id + "/x86_64/stable"_L1;
    return result;
}
}

class CatalogTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setLanguages({u"en"_s});
    }

    void parse()
    {
        const QList<App> apps = AppStream::parse(s_xml, {{}, u"/nowhere"_s, u"flathub"_s}, {u"es_ES"_s, u"es"_s});
        QCOMPARE(apps.size(), 1); // neither the add-on nor what has no name
        const App &one = apps[0];
        QCOMPARE(one.id, u"org.test.Writer"_s);
        QCOMPARE(one.name, u"Escritor"_s);
        QCOMPARE(one.summary, u"Escriba documentos"_s);
        QCOMPARE(one.developer, u"The Testers"_s);
        QVERIFY(one.verified);
        QCOMPARE(one.lightColor, QColor(Qt::red));
        QCOMPARE(one.releases.size(), 2);
        QCOMPARE(one.releases[0].version, u"2.0"_s);
        QCOMPARE(one.keywords, QStringList{u"letters"_s});
        // They come from anybody: only pages and pictures of the web.
        QCOMPARE(one.urls.keys(), QStringList{u"homepage"_s});
        QCOMPARE(one.screenshots.size(), 1);

        const App english = AppStream::parse(s_xml, {{}, {}, u"another"_s}, {})[0];
        QCOMPARE(english.name, u"Writer"_s);
        QVERIFY(!english.verified); // only Flathub checks it
        QVERIFY(!english.description.contains("<b>"_L1)); // it was text, not a label
        QVERIFY(english.description.contains("<li>One</li>"_L1));
        QVERIFY(AppStream::parse("nonsense", {}, {}).isEmpty());
    }

    /** What is kept is the same as what is read, and it is read again when the file changes. */
    void cache()
    {
        QTemporaryDir folder;
        const AppStream::Source source{folder.filePath(u"appstream.xml.gz"_s), {}, u"flathub"_s};
        const auto write = [&](const QByteArray &xml) {
            KCompressionDevice file(source.file, KCompressionDevice::GZip);
            return file.open(QIODevice::WriteOnly) && file.write(xml) == xml.size();
        };
        const QString cache = folder.filePath(u"cache"_s);
        QVERIFY(AppStream::load(source, {}, cache).isEmpty());
        QVERIFY(write(s_xml));
        const QList<App> first = AppStream::load(source, {}, cache);
        QCOMPARE(first.size(), 1);
        QCOMPARE(QDir(cache).entryList(QDir::Files).size(), 1);
        QVERIFY(AppStream::load(source, {}, cache) == first);
        QVERIFY(write(QByteArray(s_xml).replace("<name>Writer</name>", "<name>Another writer</name>")));
        QCOMPARE(AppStream::load(source, {}, cache)[0].name, u"Another writer"_s);
    }

    void severalRemotes()
    {
        Catalog catalog({});
        catalog.setApps({app(u"a.b.One"_s, u"One"_s, {}), app(u"a.b.One"_s, u"Uno"_s, {}, u"flatpark"_s), app(u"a.b.Two"_s, u"Two"_s, {}, u"flatpark"_s)});
        QCOMPARE(catalog.count(), 2);
        QCOMPARE(catalog.card(u"a.b.One"_s)[u"name"_s], u"One"_s);
        QCOMPARE(catalog.details(u"a.b.One"_s, u"flatpark"_s)[u"name"_s], u"Uno"_s);
        QCOMPARE(catalog.remotesOf(u"a.b.One"_s).size(), 2);
        QCOMPARE(catalog.inRemote(u"flatpark"_s), (QStringList{u"a.b.One"_s, u"a.b.Two"_s}));
        QVERIFY(catalog.card(u"a.b.Three"_s).isEmpty());
    }

    void search()
    {
        Catalog catalog({});
        App mail = app(u"org.test.Mail"_s, u"Correo"_s, {u"Network"_s});
        mail.summary = u"Lea su música y sus mensajes"_s;
        catalog.setApps({mail,
                         app(u"org.test.Music"_s, u"Música"_s, {u"Audio"_s}),
                         app(u"org.test.MusicPlus"_s, u"Música Plus"_s, {u"Audio"_s}),
                         app(u"org.test.MusicMax"_s, u"Música Max"_s, {u"Audio"_s})});
        // Without accents or capital letters, and the name before the rest.
        QCOMPARE(catalog.search(u"MUSICA"_s).constFirst(), u"org.test.Music"_s);
        QCOMPARE(catalog.search(u"musica"_s).constLast(), u"org.test.Mail"_s);
        QCOMPARE(catalog.search(u"musica plus"_s), QStringList{u"org.test.MusicPlus"_s});
        // Between equals, the one that is used the most.
        QCOMPARE(catalog.search(u"musica"_s, {{u"org.test.MusicPlus"_s, 50000}})[1], u"org.test.MusicPlus"_s);
        QCOMPARE(catalog.search(u"musica"_s, {{u"org.test.MusicMax"_s, 50000}})[1], u"org.test.MusicMax"_s);
        QVERIFY(catalog.search(u"  "_s).isEmpty());
        QVERIFY(catalog.search(u"zzz"_s).isEmpty());
    }

    void categories()
    {
        Catalog catalog({});
        catalog.setApps({app(u"a.b.Game"_s, u"Game"_s, {u"Game"_s, u"Simulation"_s}), app(u"a.b.Office"_s, u"Office"_s, {u"Office"_s})});
        QCOMPARE(catalog.inCategory(u"games"_s), QStringList{u"a.b.Game"_s});
        QCOMPARE(catalog.inCategory(u"apps"_s), QStringList{u"a.b.Office"_s});
        QVERIFY(catalog.inCategory(u"nonsense"_s).isEmpty());
        for (const bool games : {true, false}) {
            const QVariantList all = Catalog::categories(games);
            QVERIFY(all.size() > 3);
            for (const QVariant &one : all) {
                QVERIFY(!one.toMap()[u"title"_s].toString().isEmpty());
            }
        }
    }

    void list()
    {
        QTemporaryDir folder;
        Catalog catalog({});
        Curated curated(folder.path());
        curated.take(u"popular"_s, R"({"hits": [{"app_id": "a.b.Two", "installs_last_month": 9}]})");
        catalog.setApps({app(u"a.b.One"_s, u"One"_s, {u"Office"_s}),
                         app(u"a.b.Two"_s, u"Two"_s, {u"Office"_s}, u"flatpark"_s),
                         app(u"a.b.Zero"_s, u"A zero"_s, {u"Game"_s})});
        AppList list;
        list.setCatalog(&catalog);
        list.setCurated(&curated);
        list.setIds({u"a.b.Two"_s, u"a.b.Nothing"_s, u"a.b.One"_s});
        QTRY_COMPARE(list.shown(), (QStringList{u"a.b.Two"_s, u"a.b.One"_s}));
        QCOMPARE(list.data(list.index(0), AppList::AppRole).toMap()[u"name"_s], u"Two"_s);
        list.setKind(u"category"_s);
        list.setValue(u"apps"_s);
        list.setOrder(u"name"_s);
        QTRY_COMPARE(list.shown(), (QStringList{u"a.b.One"_s, u"a.b.Two"_s}));
        list.setOrder(u"popular"_s);
        QTRY_COMPARE(list.shown(), (QStringList{u"a.b.Two"_s, u"a.b.One"_s}));
        list.setRemote(u"flathub"_s);
        QTRY_COMPARE(list.shown(), QStringList{u"a.b.One"_s});
        list.setRemote({});
        list.setLimit(1);
        QTRY_COMPARE(list.shown(), QStringList{u"a.b.Two"_s});
    }
};

QTEST_GUILESS_MAIN(CatalogTest)
#include "catalogtest.moc"

#include "curated.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class CuratedTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void lists()
    {
        QTemporaryDir folder;
        Curated curated(folder.path());
        QVERIFY(curated.take(u"week"_s, R"({"apps": [{"app_id": "a.b.One"}, {"app_id": "a.b.Two"}]})"));
        QVERIFY(curated.take(u"today"_s, R"({"app_id": "a.b.Two"})"));
        QCOMPARE(curated.featured(), (QStringList{u"a.b.Two"_s, u"a.b.One"_s}));
        QVERIFY(curated.take(u"popular"_s, R"({"hits": [{"app_id": "a.b.One", "installs_last_month": 7}, {"app_id": "a.b.Three"}]})"));
        QCOMPARE(curated.popular(), (QStringList{u"a.b.One"_s, u"a.b.Three"_s}));
        QCOMPARE(curated.installs().value(u"a.b.One"_s), 7);
        QVERIFY(curated.trending().isEmpty());
    }

    void ratings()
    {
        QTemporaryDir folder;
        Curated curated(folder.path());
        // With its two names, they are added up.
        QVERIFY(curated.take(u"ratings"_s, R"({"a.b.One": {"star1": 1, "star5": 1}, "a.b.One.desktop": {"star5": 2}, "a.b.Two": {"star3": 0}})"));
        QCOMPARE(curated.rating(u"a.b.One"_s)[u"votes"_s].toInt(), 4);
        QCOMPARE(curated.rating(u"a.b.One"_s)[u"stars"_s].toDouble(), 4.0);
        QCOMPARE(curated.rating(u"a.b.Two"_s)[u"votes"_s].toInt(), 0);
    }

    void nonsense_data()
    {
        QTest::addColumn<QByteArray>("answer");
        QTest::newRow("nothing") << QByteArray();
        QTest::newRow("a page") << QByteArray("<html>Bad gateway</html>");
        QTest::newRow("another thing") << QByteArray(R"({"hits": 3, "apps": "x", "app_id": 5})");
        QTest::newRow("a list") << QByteArray(R"([1, 2])");
    }
    void nonsense()
    {
        QFETCH(QByteArray, answer);
        QTemporaryDir folder;
        Curated curated(folder.path());
        for (const QString &list : {u"today"_s, u"week"_s, u"popular"_s, u"ratings"_s}) {
            QVERIFY(!curated.take(list, answer));
        }
    }
};

QTEST_GUILESS_MAIN(CuratedTest)
#include "curatedtest.moc"

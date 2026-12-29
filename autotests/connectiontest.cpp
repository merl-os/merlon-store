#include "connection.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using namespace Qt::StringLiterals;

class ConnectionTest : public QObject
{
    Q_OBJECT

    /** One that answers this to everything. @return its address */
    static QUrl serve(QTcpServer &server, const QByteArray &answer)
    {
        server.listen(QHostAddress::LocalHost);
        connect(&server, &QTcpServer::newConnection, &server, [&server, answer] {
            QTcpSocket *socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [socket, answer] {
                socket->write(answer);
                socket->disconnectFromHost();
            });
        });
        return QUrl(u"http://127.0.0.1:%1/"_s.arg(server.serverPort()));
    }

private Q_SLOTS:
    void failsAndComesBack()
    {
        QTcpServer closed;
        QVERIFY(closed.listen(QHostAddress::LocalHost));
        const QUrl nobody(u"http://127.0.0.1:%1/"_s.arg(closed.serverPort()));
        closed.close();
        QTcpServer open;
        // Something that is not there is also an answer.
        const QUrl somebody = serve(open, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");

        Connection connection;
        QNetworkAccessManager manager;
        connection.watch(&manager);
        QSignalSpy told(&connection, &Connection::failingChanged);
        QSignalSpy again(&connection, &Connection::attemptChanged);
        const auto ask = [&](const QUrl &address) {
            const std::unique_ptr<QNetworkReply> reply(manager.get(QNetworkRequest(address)));
            QSignalSpy finished(reply.get(), &QNetworkReply::finished);
            const bool done = finished.wait();
            QCoreApplication::processEvents();
            return done;
        };
        QVERIFY(ask(nobody));
        QVERIFY(!connection.isFailing()); // it can be only that server
        QVERIFY(ask(nobody));
        QTRY_VERIFY(connection.isFailing());
        QVERIFY(ask(nobody));
        QCOMPARE(told.size(), 1);
        QCOMPARE(again.size(), 0);
        QVERIFY(ask(somebody));
        QTRY_VERIFY(!connection.isFailing());
        QCOMPARE(again.size(), 1); // what was missing is asked for again
    }

    /** Leaving a page before its pictures come is not a failure. */
    void cancelled()
    {
        QTcpServer silent;
        QVERIFY(silent.listen(QHostAddress::LocalHost));
        Connection connection;
        QNetworkAccessManager manager;
        connection.watch(&manager);
        for (int i = 0; i < 3; ++i) {
            const std::unique_ptr<QNetworkReply> reply(manager.get(QNetworkRequest(QUrl(u"http://127.0.0.1:%1/"_s.arg(silent.serverPort())))));
            QTest::qWait(20);
            reply->abort();
        }
        QTest::qWait(20);
        QVERIFY(!connection.isFailing());
    }

    /** A firewall that does not answer. */
    void timeout()
    {
        QTcpServer silent;
        QVERIFY(silent.listen(QHostAddress::LocalHost));
        Connection connection;
        QNetworkAccessManager manager;
        manager.setTransferTimeout(50);
        connection.watch(&manager);
        for (int i = 0; i < 2; ++i) {
            manager.get(QNetworkRequest(QUrl(u"http://127.0.0.1:%1/"_s.arg(silent.serverPort()))));
        }
        QTRY_VERIFY(connection.isFailing());
    }
};

QTEST_GUILESS_MAIN(ConnectionTest)
#include "connectiontest.moc"

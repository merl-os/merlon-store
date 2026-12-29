#include "connection.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>

namespace
{
/** Only one can be the fault of that server. */
constexpr int s_enough = 2;
constexpr int s_minutes = 2;
}

Connection::Connection(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(std::chrono::minutes(s_minutes));
    connect(&m_timer, &QTimer::timeout, this, &Connection::retry);
}

void Connection::watch(QNetworkAccessManager *manager)
{
    // The answer is only there while it is being told, in its thread.
    connect(
        manager,
        &QNetworkAccessManager::finished,
        manager,
        [this](QNetworkReply *reply) {
            if (reply->attribute(QNetworkRequest::SourceIsFromCacheAttribute).toBool()) {
                return;
            }
            const auto error = reply->error();
            const bool answered = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid();
            // What is cancelled is what is no longer on screen.
            if (answered || (error != QNetworkReply::NoError && error != QNetworkReply::OperationCanceledError)) {
                QMetaObject::invokeMethod(this, [this, answered] {
                    tell(answered);
                });
            }
        },
        Qt::DirectConnection);
}

bool Connection::isFailing() const
{
    return m_failures >= s_enough;
}

int Connection::attempt() const
{
    return m_attempt;
}

void Connection::retry()
{
    ++m_attempt;
    Q_EMIT attemptChanged();
}

void Connection::tell(bool answered)
{
    const bool before = isFailing();
    m_failures = answered ? 0 : m_failures + 1;
    if (before == isFailing()) {
        return;
    }
    Q_EMIT failingChanged();
    if (isFailing()) {
        m_timer.start();
    } else {
        m_timer.stop();
        retry(); // the rest of what is missing
    }
}

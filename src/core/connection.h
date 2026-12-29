#pragma once

#include <QObject>
#include <QTimer>

class QNetworkAccessManager;

/**
 * Whether the network answers, to say so and to ask again for what is missing. A firewall that asks before letting a program
 * through, such as OpenSnitch, looks like a network that does not work until it is answered.
 */
class Connection : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool failing READ isFailing NOTIFY failingChanged)
    /** Changes when it is worth asking again for what failed. */
    Q_PROPERTY(int attempt READ attempt NOTIFY attemptChanged)
public:
    explicit Connection(QObject *parent = nullptr);

    /** Learns from all that this one asks for. It can be of another thread. */
    void watch(QNetworkAccessManager *manager);

    bool isFailing() const;
    int attempt() const;
    Q_INVOKABLE void retry();

    /** One answer, or its lack. */
    void tell(bool answered);

Q_SIGNALS:
    void failingChanged();
    void attemptChanged();

private:
    QTimer m_timer;
    int m_failures = 0; ///< without any answer in between
    int m_attempt = 0;
};

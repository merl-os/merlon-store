#pragma once

#include "library.h"

#include <QObject>

/**
 * Looks for updates without opening the window, and says it once for each new version. A timer of systemd
 * starts it every day.
 */
class UpdateNotice : public QObject
{
    Q_OBJECT
public:
    explicit UpdateNotice(QObject *parent = nullptr);

    void start(const QStringList &remoteFiles);

    /** "Krita, Kate and 3 more". @param updates as in Library */
    static QString names(const QVariantList &updates);

Q_SIGNALS:
    void finished();

private Q_SLOTS:
    /** What lets the window come to the front. It is told before invoked(). */
    void allowed(uint id, const QString &token);
    void invoked(uint id, const QString &action);
    void closed(uint id);

private:
    void look();
    /** @param which what makes them different from those of another day */
    void notify(const QVariantList &updates, const QStringList &which);
    static void remember(const QStringList &which);

    Library m_library;
    QString m_token;
    uint m_id = 0;
    bool m_looked = false;
};

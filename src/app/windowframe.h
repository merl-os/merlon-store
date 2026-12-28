#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickWindow>

#include <memory>

class KWindowShadow;

/**
 * What a window without decoration has to do by itself: its shadow, the same as that of
 * PlasmaCenter's decoration.
 */
class WindowFrame : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QQuickWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(bool shadow READ hasShadow WRITE setShadow NOTIFY shadowChanged)
public:
    explicit WindowFrame(QObject *parent = nullptr);
    ~WindowFrame() override;

    QQuickWindow *window() const;
    void setWindow(QQuickWindow *window);
    bool hasShadow() const;
    void setShadow(bool shadow);

    bool eventFilter(QObject *watched, QEvent *event) override;

Q_SIGNALS:
    void windowChanged();
    void shadowChanged();

private:
    void updateShadow();

    QPointer<QQuickWindow> m_window;
    std::unique_ptr<KWindowShadow> m_current;
    bool m_shadow = true;
};

#include "application.h"
#include "updatenotice.h"

#include <KAboutData>
#include <KCrash>
#include <KDBusService>
#include <KIconTheme>
#include <KLocalizedString>
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    KIconTheme::initTheme();
    // With QApplication, the platform theme of Plasma chooses the style of the controls: that of the global theme.
    QApplication app(argc, argv);
    if (const QString style = QQuickStyle::name(); style.isEmpty() || style == "Fusion"_L1) {
        QQuickStyle::setStyle(u"org.kde.desktop"_s); // outside Plasma
    }

    // When running from the build directory, translations are not installed yet.
    const QDir buildLocale(QCoreApplication::applicationDirPath() + "/../locale"_L1);
    if (buildLocale.exists()) {
        KLocalizedString::addDomainLocaleDir("appstore", buildLocale.absolutePath());
    }
    KLocalizedString::setApplicationDomain("appstore");

    KAboutData about(u"appstore"_s, i18nc("@title application name", "Store"), u"0.1.0"_s);
    about.setOrganizationDomain("plasmacenter");
    about.setDesktopFileName(u"appstore"_s);
    about.setLicense(KAboutLicense::GPL_V3, KAboutLicense::OrLaterVersions);
    KAboutData::setApplicationData(about);
    QApplication::setWindowIcon(QIcon::fromTheme(u"appstore"_s, QIcon(u":/qt/qml/org/appstore/ui/appstore.svg"_s)));
    KCrash::initialize();
    // The window has round corners.
    QQuickWindow::setDefaultAlphaBuffer(true);

    QCommandLineParser parser;
    about.setupCommandLine(&parser);
    parser.addPositionalArgument(
        u"page"_s,
        i18nc("@info:shell", "Page to open: home, apps, games, packages, library or settings; app/<id> or search/<text>; or the address of an application"),
        u"[page]"_s);
    parser.addOption({u"screenshot"_s, i18nc("@info:shell", "Save a picture of the window to a file and quit"), u"file"_s});
    parser.addOption({u"after"_s, i18nc("@info:shell", "Seconds to wait before the picture"), u"seconds"_s, u"8"_s});
    parser.addOption({u"notify-updates"_s, i18nc("@info:shell", "Look for updates, say it in a notification if there are any, and quit")});
    parser.process(app);
    about.processCommandLine(&parser);

    if (parser.isSet(u"screenshot"_s)) {
        Application application;
        if (!application.load()) {
            return 1;
        }
        application.show(Application::page(parser.positionalArguments().value(0)));
        QTimer::singleShot(int(parser.value(u"after"_s).toDouble() * 1000), &app, [&] {
            QCoreApplication::exit(application.window()->grabWindow().save(parser.value(u"screenshot"_s)) ? 0 : 1);
        });
        return app.exec();
    }

    if (parser.isSet(u"notify-updates"_s)) {
        UpdateNotice notice;
        QObject::connect(&notice, &UpdateNotice::finished, &app, &QCoreApplication::quit, Qt::QueuedConnection);
        notice.start(Application::remoteFiles());
        return app.exec();
    }

    KDBusService service(KDBusService::Unique);
    Application application;
    if (!application.load()) {
        return 1;
    }
    QObject::connect(&service, &KDBusService::activateRequested, &application, [&](const QStringList &arguments) {
        application.show(Application::page(arguments.value(1)));
    });
    application.show(Application::page(parser.positionalArguments().value(0)));
    return app.exec();
}

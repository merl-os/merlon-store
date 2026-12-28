#include "app.h"

QDataStream &operator<<(QDataStream &stream, const App::Screenshot &shot)
{
    return stream << shot.thumbnail << shot.image << shot.caption << shot.width << shot.height;
}

QDataStream &operator>>(QDataStream &stream, App::Screenshot &shot)
{
    return stream >> shot.thumbnail >> shot.image >> shot.caption >> shot.width >> shot.height;
}

QDataStream &operator<<(QDataStream &stream, const App::Release &release)
{
    return stream << release.version << release.date << release.notes;
}

QDataStream &operator>>(QDataStream &stream, App::Release &release)
{
    return stream >> release.version >> release.date >> release.notes;
}

QDataStream &operator<<(QDataStream &stream, const App &app)
{
    return stream << app.id << app.name << app.summary << app.description << app.developer << app.license << app.icon << app.categories << app.keywords
                  << app.screenshots << app.releases << app.urls << app.lightColor << app.darkColor << app.remote << app.ref << app.package << app.verified
                  << app.desktop;
}

QDataStream &operator>>(QDataStream &stream, App &app)
{
    return stream >> app.id >> app.name >> app.summary >> app.description >> app.developer >> app.license >> app.icon >> app.categories >> app.keywords
        >> app.screenshots >> app.releases >> app.urls >> app.lightColor >> app.darkColor >> app.remote >> app.ref >> app.package >> app.verified
        >> app.desktop;
}

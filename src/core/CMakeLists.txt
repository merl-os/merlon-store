add_library(appstore_core STATIC
    app.cpp
    applist.cpp
    appstream.cpp
    catalog.cpp
    connection.cpp
    curated.cpp
    flatpakworker.cpp
    library.cpp
    ostree.cpp
    permissions.cpp
    systempackages.cpp
)
target_include_directories(appstore_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(appstore_core
    PUBLIC Qt6::Core Qt6::DBus Qt6::Gui Qt6::Network
    PRIVATE Qt6::Concurrent KF6::Archive KF6::CoreAddons KF6::I18n PkgConfig::Flatpak
)

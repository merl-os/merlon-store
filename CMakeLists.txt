cmake_minimum_required(VERSION 3.22)
project(appstore VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ECM 6.16 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMAddTests)
include(FeatureSummary)

find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Core DBus Gui Network Widgets Qml Quick QuickControls2 Test)
find_package(KF6 6.18 REQUIRED COMPONENTS Archive ColorScheme Config CoreAddons Crash DBusAddons I18n IconThemes Kirigami WindowSystem)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Flatpak REQUIRED IMPORTED_TARGET flatpak>=1.14)
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

add_definitions(-DTRANSLATION_DOMAIN="appstore")

add_subdirectory(src/core)
add_subdirectory(src/app)
if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()

ki18n_install(po)
install(FILES data/appstore.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES data/appstore.svg DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
install(FILES data/remotes/flathub.flatpakrepo data/remotes/flatpark.flatpakrepo DESTINATION ${KDE_INSTALL_DATADIR}/appstore/remotes)

configure_file(data/systemd/appstore-updates.service.in appstore-updates.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/appstore-updates.service data/systemd/appstore-updates.timer DESTINATION ${KDE_INSTALL_DATADIR}/systemd/user)
# In share and not in lib because that is also where systemd looks in the folder of a user. It is asked
# for by the session itself, without anybody having to turn it on.
install(CODE "
    set(wants \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${KDE_INSTALL_DATADIR}/systemd/user/graphical-session.target.wants\")
    file(MAKE_DIRECTORY \"\${wants}\")
    file(CREATE_LINK ../appstore-updates.timer \"\${wants}/appstore-updates.timer\" SYMBOLIC)
")

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)

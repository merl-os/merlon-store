# Everything but main(), so that the tests can use it too.
qt_add_library(appstore_ui STATIC
    appearance.cpp
    application.cpp
    captionglyph.cpp
    settings.cpp
    updatenotice.cpp
    windowframe.cpp
)
file(GLOB pages RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS qml/*.qml)
set_source_files_properties(qml/Look.qml qml/Options.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
foreach(page ${pages})
    get_filename_component(name ${page} NAME)
    set_source_files_properties(${page} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
set_source_files_properties(${PROJECT_SOURCE_DIR}/data/appstore.svg PROPERTIES QT_RESOURCE_ALIAS appstore.svg)
qt_add_qml_module(appstore_ui
    URI org.appstore.ui
    VERSION 1.0
    NO_PLUGIN
    QML_FILES ${pages}
    RESOURCES ${PROJECT_SOURCE_DIR}/data/appstore.svg
)
target_include_directories(appstore_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(appstore_ui PUBLIC
    appstore_core
    Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets
    KF6::ColorScheme KF6::ConfigCore KF6::ConfigGui KF6::I18n KF6::I18nQml KF6::WindowSystem
)

add_executable(appstore main.cpp)
target_link_libraries(appstore PRIVATE appstore_ui KF6::CoreAddons KF6::Crash KF6::DBusAddons KF6::IconThemes)
install(TARGETS appstore ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION ${KDE_INSTALL_DATADIR}/licenses/appstore)

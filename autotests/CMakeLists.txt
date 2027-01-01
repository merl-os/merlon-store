ecm_add_tests(
    catalogtest.cpp
    connectiontest.cpp
    curatedtest.cpp
    librarytest.cpp
    ostreetest.cpp
    permissionstest.cpp
    systempackagestest.cpp
    LINK_LIBRARIES appstore_core KF6::Archive KF6::I18n Qt6::Test
)

ecm_add_test(windowtest.cpp
    TEST_NAME windowtest
    LINK_LIBRARIES appstore_ui KF6::I18n Qt6::Test
)
set_tests_properties(windowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(NAME translations COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/translations.py)
endif()

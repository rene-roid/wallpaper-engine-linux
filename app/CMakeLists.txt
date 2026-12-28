cmake_minimum_required(VERSION 3.21)
project(wallpaper-engine-linux LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
find_package(Qt6 6.9 REQUIRED COMPONENTS Quick QuickControls2 DBus Network LinguistTools)
qt_standard_project_setup(REQUIRES 6.9)

# Property conditions are evaluated with the same code the plugin uses.
set(UTILS ../build/src/plugin/contents/ui/js/utils.mjs)
set_source_files_properties(${UTILS} PROPERTIES QT_RESOURCE_ALIAS utils.mjs)
set(QML Main Style Parts Filters Gallery Details Options ColorButton SettingsWindow)
list(TRANSFORM QML REPLACE "(.+)" "qml/\\1.qml")
foreach(file ${QML})
    get_filename_component(name ${file} NAME)
    set_source_files_properties(${file} PROPERTIES QT_RESOURCE_ALIAS ${name})
endforeach()
set_source_files_properties(qml/Style.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_executable(wallpaper-engine-linux main.cpp core.cpp workshop.cpp ui.cpp)
qt_add_qml_module(wallpaper-engine-linux URI Wel QML_FILES ${QML} ${UTILS} NO_PLUGIN)
target_link_libraries(wallpaper-engine-linux PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Network ${CMAKE_DL_LIBS})
qt_add_translations(wallpaper-engine-linux TS_FILES i18n/es.ts RESOURCE_PREFIX /i18n)

qt_add_executable(test-wel EXCLUDE_FROM_ALL test.cpp core.cpp workshop.cpp)
target_link_libraries(test-wel PRIVATE Qt6::Gui Qt6::DBus ${CMAKE_DL_LIBS})

install(TARGETS wallpaper-engine-linux)
install(FILES wallpaper-engine-linux.desktop DESTINATION share/applications)

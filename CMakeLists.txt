cmake_minimum_required(VERSION 3.21...4.2)
project(ShortsDrop VERSION 0.1.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Where is Qt ----
# SD_QT_DIR is the Qt kit folder, e.g. D:/Qt/6.8.3/mingw_64. First match wins:
#   1. -DSD_QT_DIR=... (or an explicit -DCMAKE_PREFIX_PATH=...)
#   2. QT_DIR=... line in build.local (git-ignored, build-release.bat writes it)
#   3. QTDIR environment variable
if(NOT SD_QT_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/build.local")
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/build.local" sd_local_qt REGEX "^QT_DIR=" LIMIT_COUNT 1)
    if(sd_local_qt)
        string(REGEX REPLACE "^QT_DIR=" "" sd_local_qt "${sd_local_qt}")
        string(STRIP "${sd_local_qt}" sd_local_qt)
        file(TO_CMAKE_PATH "${sd_local_qt}" SD_QT_DIR)
    endif()
endif()
if(NOT SD_QT_DIR AND DEFINED ENV{QTDIR})
    file(TO_CMAKE_PATH "$ENV{QTDIR}" SD_QT_DIR)
endif()
set(SD_QT_DIR "${SD_QT_DIR}" CACHE PATH "Qt kit folder, e.g. D:/Qt/6.8.3/mingw_64")
if(SD_QT_DIR)
    list(PREPEND CMAKE_PREFIX_PATH "${SD_QT_DIR}")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick Widgets)
qt_standard_project_setup(REQUIRES 6.8)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options($<$<CONFIG:Release>:-O2>)
    add_link_options($<$<CONFIG:Release>:-s>)
endif()

qt_add_executable(ShortsDrop WIN32
    src/main.cpp
    src/HotkeyHook.cpp
    src/HotkeyHook.h
    src/ToolManager.cpp
    src/ToolManager.h
    src/VideoPool.cpp
    src/VideoPool.h
    src/Telegram.cpp
    src/Telegram.h
    src/TrayIcon.cpp
    src/TrayIcon.h
    src/Logging.cpp
    src/Logging.h
)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(ShortsDrop
    URI ShortsDrop
    VERSION 1.0
    QML_FILES
        qml/Theme.qml
        qml/Overlay.qml
        qml/FlatButton.qml
        qml/Segmented.qml
        qml/Stepper.qml
        qml/HotkeyRecorder.qml
        qml/ProgressLine.qml
        qml/SettingRow.qml
    SOURCES
        src/AppController.cpp
        src/AppController.h
)

target_include_directories(ShortsDrop PRIVATE src)
target_compile_definitions(ShortsDrop PRIVATE SD_VERSION="${PROJECT_VERSION}")
target_link_libraries(ShortsDrop PRIVATE
    Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::Widgets
    user32
)

find_program(WINDEPLOYQT windeployqt HINTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" REQUIRED)
set(SD_WINDEPLOYQT_ARGS
    --qmldir "${CMAKE_SOURCE_DIR}/qml"
    --no-translations
    --no-system-d3d-compiler
    --no-system-dxc-compiler
    --no-opengl-sw
    --no-ffmpeg
    --skip-plugin-types qmltooling,networkinformation,generic,platforminputcontexts,imageformats,iconengines
)

# Dev runs straight from the build dir
add_custom_command(TARGET ShortsDrop POST_BUILD
    COMMAND "${WINDEPLOYQT}" --dir "$<TARGET_FILE_DIR:ShortsDrop>" ${SD_WINDEPLOYQT_ARGS} "$<TARGET_FILE:ShortsDrop>"
    COMMENT "Deploying Qt runtime to the build dir"
)

# ---- Deploy: cmake --install <build> --prefix <dir> (see build-release.bat) ----
install(TARGETS ShortsDrop RUNTIME DESTINATION .)
install(CODE "
    set(WINDEPLOYQT \"${WINDEPLOYQT}\")
    set(SD_WINDEPLOYQT_ARGS \"${SD_WINDEPLOYQT_ARGS}\")
")
install(CODE [[
    execute_process(
        COMMAND "${WINDEPLOYQT}" --release ${SD_WINDEPLOYQT_ARGS} "${CMAKE_INSTALL_PREFIX}/ShortsDrop.exe"
        RESULT_VARIABLE result
        OUTPUT_QUIET
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "windeployqt failed: ${result}")
    endif()
    file(GLOB_RECURSE debug_files "${CMAKE_INSTALL_PREFIX}/*.debug")
    if(debug_files)
        file(REMOVE ${debug_files})
    endif()
]])

cmake_minimum_required(VERSION 3.16)
cmake_policy(SET CMP0091 NEW)
project(DCQuestCompleter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(WIN32)
    set(APP_ICON_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    file(WRITE "${APP_ICON_RESOURCE}"
            "IDI_ICON1 ICON DISCARDABLE \"${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.ico\"")
endif()

add_executable(DCQuestCompleter
        launcher/main.cpp
        launcher/MainWindow.h
        launcher/MainWindow.cpp
        launcher/GameModel.h
        launcher/ButtonDelegate.h
        resources/resources.qrc
        ${APP_ICON_RESOURCE}
)

include_directories(${CMAKE_SOURCE_DIR}/include)

# Dummy game process, placed next to the app
add_executable(runner runner/runner.cpp)
if(WIN32)
    set_property(TARGET runner PROPERTY WIN32_EXECUTABLE true)
endif()
if(MINGW)
    target_link_options(runner PRIVATE -static)
elseif(MSVC)
    set_property(TARGET runner PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
add_dependencies(DCQuestCompleter runner)
if(UNIX AND NOT APPLE)
    find_package(X11 REQUIRED)
    target_link_libraries(runner PRIVATE X11::X11)
endif()

find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        Network
        REQUIRED)

target_link_libraries(DCQuestCompleter PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
)

if(WIN32)
    get_target_property(_qmake_executable Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET DCQuestCompleter POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --verbose 0
                --no-compiler-runtime
                --no-translations
                $<$<CONFIG:Release>:--release>
                $<$<CONFIG:Debug>:--debug>
                "$<TARGET_FILE:DCQuestCompleter>"
                COMMENT "Deploying Qt dependencies..."
        )
    else()
        message(WARNING "windeployqt not found!")
    endif()
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set_property(TARGET DCQuestCompleter PROPERTY WIN32_EXECUTABLE true)
endif()

# Packaging
set(APP_VERSION "1.1.0" CACHE STRING "Package version")
if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)
    # app and runner must stay in the same folder
    set(APP_DIR ${CMAKE_INSTALL_LIBDIR}/dcquestcompleter)
    install(TARGETS DCQuestCompleter runner RUNTIME DESTINATION ${APP_DIR})
    file(CREATE_LINK ../${APP_DIR}/DCQuestCompleter ${CMAKE_BINARY_DIR}/dcquestcompleter.link SYMBOLIC)
    install(FILES ${CMAKE_BINARY_DIR}/dcquestcompleter.link
            DESTINATION ${CMAKE_INSTALL_BINDIR} RENAME dcquestcompleter)
    install(FILES packaging/dcquestcompleter.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES public/icon.png RENAME dcquestcompleter.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/dcquestcompleter)

    set(CPACK_PACKAGE_NAME dcquestcompleter)
    set(CPACK_PACKAGE_VERSION ${APP_VERSION})
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Dummy game launcher for Discord quests")
    set(CPACK_PACKAGE_CONTACT "https://github.com/Gerxok/DCQuestCompleter")
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
    set(CPACK_RPM_PACKAGE_LICENSE MIT)
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
            /usr/share/applications /usr/share/icons /usr/share/icons/hicolor
            /usr/share/icons/hicolor/128x128 /usr/share/icons/hicolor/128x128/apps /usr/share/licenses)
    include(CPack)
endif()

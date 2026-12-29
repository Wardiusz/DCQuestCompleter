cmake_minimum_required(VERSION 3.16)
project(DCQuestCompleter LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui Widgets Network)

add_library(launcher STATIC
        launcher/headers/MainWindow.h
        launcher/MainWindow.cpp
        launcher/headers/GameModel.h
        launcher/headers/ButtonDelegate.h
        launcher/headers/RunnerProcess.h
        launcher/RunnerProcess.cpp
)
set_target_properties(launcher PROPERTIES AUTOMOC ON)
target_include_directories(launcher PUBLIC launcher)
target_link_libraries(launcher PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)

add_executable(DCQuestCompleter launcher/main.cpp resources/resources.qrc)
set_target_properties(DCQuestCompleter PROPERTIES AUTORCC ON)
target_link_libraries(DCQuestCompleter PRIVATE launcher)

if(WIN32)
    set(APP_ICON_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")

    file(WRITE "${APP_ICON_RESOURCE}"
            "IDI_ICON1 ICON DISCARDABLE \"${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.ico\"")

    target_sources(DCQuestCompleter PRIVATE "${APP_ICON_RESOURCE}")

    set_property(TARGET DCQuestCompleter PROPERTY WIN32_EXECUTABLE "$<CONFIG:Release>")

    get_target_property(_qmake_executable Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_executable}" DIRECTORY)

    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET DCQuestCompleter POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                --verbose 0
                --no-compiler-runtime
                --no-translations
                "$<IF:$<CONFIG:Debug>,--debug,--release>"
                "$<TARGET_FILE:DCQuestCompleter>"
                WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
                COMMENT "Deploying Qt dependencies..."
                VERBATIM)
    else()
        message(WARNING "windeployqt not found!")
    endif()

elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(GNUInstallDirs)
    # Some Qt builds protect their exported data (e.g. QTimer::staticMetaObject).
    # Compile both the static library and its consumers, including RCC, with full
    # PIC. PIE alone can still produce COPY relocations in the final executable.
    if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|IntelLLVM)$")
        target_compile_options(launcher PUBLIC -fPIC)
    endif()

    add_executable(dcquest-runner runner/linux.cpp)
    add_dependencies(DCQuestCompleter dcquest-runner)

    install(TARGETS DCQuestCompleter dcquest-runner RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES resources/DCQuestCompleter.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES public/icon.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/128x128/apps
            RENAME DCQuestCompleter.png)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/DCQuestCompleter)

    option(BUILD_TESTING "Build Linux integration tests" OFF)

    if(BUILD_TESTING)
        enable_testing()

        find_package(Qt6 6.2 REQUIRED COMPONENTS Test)

        add_executable(launcher_tests tests/LauncherTests.cpp resources/resources.qrc)

        set_target_properties(launcher_tests PROPERTIES AUTOMOC ON AUTORCC ON)

        target_link_libraries(launcher_tests PRIVATE launcher Qt6::Test)

        add_dependencies(launcher_tests dcquest-runner)

        add_test(NAME launcher_tests COMMAND launcher_tests)
        set_tests_properties(launcher_tests PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60)

        if(CMAKE_READELF)
            add_test(NAME qt_no_copy_relocations
                    COMMAND "${CMAKE_READELF}" -Wr "$<TARGET_FILE:DCQuestCompleter>")
            set_tests_properties(qt_no_copy_relocations PROPERTIES
                    FAIL_REGULAR_EXPRESSION "R_[A-Za-z0-9_]+_COPY[^\n]*@Qt_6")
        endif()
    endif()
else()
    message(FATAL_ERROR "DCQuestCompleter supports Windows and Linux.")
endif()

cmake_minimum_required(VERSION 3.19)

set(LOCALGEN_FULL_VERSION "6.0.0-beta.5")
string(REGEX MATCH "^([0-9]+(\\.[0-9]+(\\.[0-9]+)?)?)" _DUMMY "${LOCALGEN_FULL_VERSION}")
set(LOCALGEN_NUMERIC_VERSION "${CMAKE_MATCH_1}")

project(LocalGen-new VERSION ${LOCALGEN_NUMERIC_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OPTIMIZE_DEPENDENCIES ON)

if(POLICY CMP0156)
    cmake_policy(SET CMP0156 NEW)
    set(QT_FORCE_CMP0156_TO_NEW ON)
endif()

option(LOCALGEN_BUILD_GUI "Build the Qt desktop GUI application" ON)
option(LOCALGEN_BUILD_CLI "Build CLI tools (localgen-sim, localgen-map, localgen-replay)" ON)
option(LOCALGEN_UNITY_BUILD "Enable Unity Build for UI sources" ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-pipe)
endif()

if(LOCALGEN_BUILD_GUI)
    if(APPLE)
        unset(WrapOpenGL_AGL CACHE)
        set(WrapOpenGL_AGL "-framework OpenGL")
    endif()

    find_package(Qt6 6.7 REQUIRED COMPONENTS Widgets Svg Network)
else()
    find_package(Qt6 6.7 REQUIRED COMPONENTS Core)
endif()

set(LOCALGEN_CORE_SOURCES
    src/core/board.hpp
    src/core/bot.h
    src/core/game.hpp
    src/core/map.hpp
    src/core/mapgen.hpp
    src/core/message.hpp
    src/core/modifiers.hpp
    src/core/move.hpp
    src/core/player.hpp
    src/core/replay.hpp
    src/core/replayIO.hpp
    src/core/tile.hpp
    src/core/utils.hpp
    src/core/vision.hpp
)

set(LOCALGEN_BOT_SOURCES
    src/bots/smartRandomBot.cpp
    src/bots/xiaruizeBot.cpp
    src/bots/szlyBot.cpp
    src/bots/zlyBot.cpp
    src/bots/zlyBot_v2.cpp
    src/bots/zlyBot_v2.1.cpp
    src/bots/gcBot.cpp
    src/bots/gcBot_v2.cpp
    src/bots/ktqBot.cpp
    src/bots/oimBot.cpp
    src/bots/KutuBot.cpp
    src/bots/LyBot.cpp
)

set_source_files_properties(${LOCALGEN_CORE_SOURCES} ${LOCALGEN_BOT_SOURCES}
    PROPERTIES SKIP_AUTOGEN ON
)

add_library(localgen_core INTERFACE)
target_include_directories(localgen_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_definitions(localgen_core INTERFACE
    APP_VERSION_STRING="${LOCALGEN_FULL_VERSION}"
)
target_link_libraries(localgen_core INTERFACE Qt6::Core)

if(LOCALGEN_BUILD_GUI OR LOCALGEN_BUILD_CLI)
    add_library(localgen_bots OBJECT ${LOCALGEN_BOT_SOURCES})
    set_target_properties(localgen_bots PROPERTIES
        AUTOMOC OFF
        AUTOUIC OFF
        AUTORCC OFF
    )
    target_include_directories(localgen_bots PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
endif()

if(LOCALGEN_BUILD_GUI)
    set(LOCALGEN_PLATFORM_RESOURCES)

    if(WIN32)
        if(NOT DEFINED PROJECT_VERSION_TWEAK OR "${PROJECT_VERSION_TWEAK}" STREQUAL "")
            set(LOCALGEN_VERSION_TWEAK 0)
        else()
            set(LOCALGEN_VERSION_TWEAK ${PROJECT_VERSION_TWEAK})
        endif()

        set(LOCALGEN_PRODUCT_NAME "LocalGen")
        set(LOCALGEN_FILE_DESCRIPTION "Local Generals.io")
        set(LOCALGEN_COMPANY_NAME "SZXC Work Group")
        set(LOCALGEN_COPYRIGHT "Copyright (C) SZXC Work Group")

        set(LOCALGEN_WIN_ICON "${CMAKE_CURRENT_SOURCE_DIR}/res/icons/icon.ico")
        set(LOCALGEN_RC_FILE "${CMAKE_CURRENT_BINARY_DIR}/localgen.rc")
        configure_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/res/localgen.rc.in"
            "${LOCALGEN_RC_FILE}"
            @ONLY
        )
        set_property(SOURCE "${LOCALGEN_RC_FILE}" APPEND PROPERTY OBJECT_DEPENDS "${LOCALGEN_WIN_ICON}")

        list(APPEND LOCALGEN_PLATFORM_RESOURCES
            ${LOCALGEN_RC_FILE}
        )
    elseif(APPLE)
        list(APPEND LOCALGEN_PLATFORM_RESOURCES
            res/icons/icon.icns
        )

        set_source_files_properties(${LOCALGEN_PLATFORM_RESOURCES} PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources"
        )
    endif()

    qt_standard_project_setup()

    qt_add_resources(LOCALGEN_QRC_SOURCES res/res.qrc)
    add_library(localgen_res OBJECT ${LOCALGEN_QRC_SOURCES})
    set_target_properties(localgen_res PROPERTIES
        AUTOMOC OFF
        AUTOUIC OFF
        AUTORCC OFF
    )
    target_link_libraries(localgen_res PRIVATE Qt6::Core)

    qt_add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        AUTORCC OFF
        AUTOGEN_ORIGIN_DEPENDS OFF
        AUTOGEN_PARALLEL AUTO
        UNITY_BUILD ${LOCALGEN_UNITY_BUILD}
        UNITY_BUILD_BATCH_SIZE 4
    )

    set(LOCALGEN_UI_SOURCES
        src/ui/mainWindow/mainWindow.cpp
        src/ui/mainWindow/mainWindow.h
        src/ui/mainWindow/mainWindow.ui
        src/ui/localGameDialog/localGameDialog.cpp
        src/ui/localGameDialog/localGameDialog.h
        src/ui/localGameDialog/localGameDialog.ui
        src/ui/localGameDialog/localGameWidgets.hpp
        src/ui/localGameDialog/playerSelector.cpp
        src/ui/localGameDialog/playerSelector.h
        src/ui/mapWidget/mapWidget.cpp
        src/ui/mapWidget/mapWidget.h
        src/ui/leaderboardWidget/leaderboardWidget.cpp
        src/ui/leaderboardWidget/leaderboardWidget.h
        src/ui/analysisChartWidget/analysisChartWidget.cpp
        src/ui/analysisChartWidget/analysisChartWidget.h
        src/ui/chatBoxWidget/chatBoxWidget.cpp
        src/ui/chatBoxWidget/chatBoxWidget.h
        src/ui/localGameWindow/localGameWindow.cpp
        src/ui/localGameWindow/localGameWindow.h
        src/ui/mapCreatorWindow/mapCreatorWindow.cpp
        src/ui/mapCreatorWindow/mapCreatorWindow.h
        src/ui/replayWindow/replayDialogs.cpp
        src/ui/replayWindow/replayDialogs.h
        src/ui/replayWindow/replayTimelineSlider.cpp
        src/ui/replayWindow/replayTimelineSlider.h
        src/ui/replayWindow/replayWindow.cpp
        src/ui/replayWindow/replayWindow.h
        src/ui/utils/appLogo.hpp
        src/ui/utils/darkModalDialog.hpp
        src/ui/utils/darkWidgets.hpp
        src/ui/utils/gameDisplay.hpp
        src/ui/utils/generalsButton.hpp
        src/ui/utils/surrenderConfirmDialog.hpp
    )

    set_source_files_properties(
        src/main.cpp
        src/ui/localGameDialog/localGameWidgets.hpp
        src/ui/utils/appLogo.hpp
        src/ui/utils/darkModalDialog.hpp
        src/ui/utils/darkWidgets.hpp
        src/ui/utils/gameDisplay.hpp
        src/ui/utils/surrenderConfirmDialog.hpp
        PROPERTIES SKIP_AUTOGEN ON
    )

    set_source_files_properties(
        src/ui/localGameWindow/localGameWindow.cpp
        src/ui/replayWindow/replayWindow.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON
    )

    target_sources(${PROJECT_NAME} PRIVATE
        src/main.cpp
        ${LOCALGEN_CORE_SOURCES}
        ${LOCALGEN_UI_SOURCES}
        ${LOCALGEN_PLATFORM_RESOURCES}
    )

    target_link_libraries(${PROJECT_NAME} PRIVATE
        localgen_core
        localgen_bots
        localgen_res
        Qt6::Widgets
        Qt6::Svg
        Qt6::Network
    )

    if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.26)
        set(LOCALGEN_COPY_DIR_CMD copy_directory_if_different)
    else()
        set(LOCALGEN_COPY_DIR_CMD copy_directory)
    endif()

    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E env COPYFILE_DISABLE=1
            ${CMAKE_COMMAND} -E ${LOCALGEN_COPY_DIR_CMD}
                ${CMAKE_CURRENT_SOURCE_DIR}/res/maps
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/maps
        COMMAND ${CMAKE_COMMAND} -E env COPYFILE_DISABLE=1
            ${CMAKE_COMMAND} -E ${LOCALGEN_COPY_DIR_CMD}
                ${CMAKE_CURRENT_SOURCE_DIR}/res/fonts
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/fonts
        COMMENT "Syncing maps and fonts to output directory"
    )

    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_ICON_FILE icon.icns
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.example.${PROJECT_NAME}"
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    )

    install(TARGETS ${PROJECT_NAME}
        BUNDLE DESTINATION .
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()

if(LOCALGEN_BUILD_CLI)
    get_property(_localgen_is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_localgen_is_multi_config)
        set(LOCALGEN_CLI_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/tools")
    else()
        set(LOCALGEN_CLI_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/tools")
    endif()

    set(LOCALGEN_CLI_TARGETS)
    foreach(_cli IN ITEMS sim map replay)
        set(_target "localgen-${_cli}")
        add_executable(${_target} "tools/${_cli}/main.cpp")
        target_include_directories(${_target} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/tools
        )
        target_link_libraries(${_target} PRIVATE localgen_core)
        set_target_properties(${_target} PROPERTIES
            AUTOMOC OFF
            AUTOUIC OFF
            AUTORCC OFF
            RUNTIME_OUTPUT_DIRECTORY "${LOCALGEN_CLI_OUTPUT_DIR}"
        )
        list(APPEND LOCALGEN_CLI_TARGETS ${_target})
    endforeach()
    target_link_libraries(localgen-sim PRIVATE localgen_bots)
    target_sources(localgen-replay PRIVATE
        tools/replay/play.cpp
        tools/replay/play.hpp
        tools/replay/terminal.cpp
        tools/replay/terminal.hpp
    )

    add_custom_target(localgen_cli
        DEPENDS ${LOCALGEN_CLI_TARGETS}
    )
endif()

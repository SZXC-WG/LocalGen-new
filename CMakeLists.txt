cmake_minimum_required(VERSION 3.19)

set(LOCALGEN_FULL_VERSION "6.0.0-dev")
string(REGEX MATCH "^([0-9]+(\\.[0-9]+(\\.[0-9]+)?)?)" _DUMMY "${LOCALGEN_FULL_VERSION}")
set(LOCALGEN_NUMERIC_VERSION "${CMAKE_MATCH_1}")

project(LocalGen-new VERSION ${LOCALGEN_NUMERIC_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    unset(WrapOpenGL_AGL CACHE)
    set(WrapOpenGL_AGL "-framework OpenGL")
endif()

find_package(Qt6 6.7 REQUIRED COMPONENTS Widgets Svg Network)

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
set(CMAKE_AUTORCC ON)

qt_add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    APP_VERSION_STRING="${LOCALGEN_FULL_VERSION}"
)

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
    src/bots/ktqBot.cpp
    src/bots/oimBot.cpp
    src/bots/KutuBot.cpp
)

set(LOCALGEN_UI_SOURCES
    src/ui/mainWindow/mainWindow.cpp
    src/ui/mainWindow/mainWindow.h
    src/ui/mainWindow/mainWindow.ui
    src/ui/localGameDialog/localGameDialog.cpp
    src/ui/localGameDialog/localGameDialog.h
    src/ui/localGameDialog/localGameDialog.ui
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
    src/ui/utils/darkModalDialog.hpp
    src/ui/utils/darkWidgets.hpp
    src/ui/utils/gameDisplay.hpp
    src/ui/utils/generalsButton.hpp
    src/ui/utils/surrenderConfirmDialog.hpp
)

target_sources(${PROJECT_NAME} PRIVATE
    src/main.cpp
    ${LOCALGEN_CORE_SOURCES}
    ${LOCALGEN_BOT_SOURCES}
    ${LOCALGEN_UI_SOURCES}
    res/res.qrc
    ${LOCALGEN_PLATFORM_RESOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(${PROJECT_NAME} PRIVATE Qt6::Widgets Qt6::Svg Qt6::Network)

add_executable(LocalGen-bot-simulator
    simulator/botSimulator.cpp
    ${LOCALGEN_CORE_SOURCES}
    ${LOCALGEN_BOT_SOURCES}
)

target_include_directories(LocalGen-bot-simulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(LocalGen-bot-simulator PRIVATE Qt6::Core)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E env COPYFILE_DISABLE=1
        ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/res/maps
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/maps
    COMMENT "Copying maps to output directory"
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E env COPYFILE_DISABLE=1
        ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/res/fonts
            $<TARGET_FILE_DIR:${PROJECT_NAME}>/fonts
    COMMENT "Copying fonts to output directory"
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

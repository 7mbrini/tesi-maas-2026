cmake_minimum_required(VERSION 3.21)
project(maas-dev-cpp LANGUAGES CXX)

# ==============================================================================
# CONFIGURAZIONE MACRO (ON / OFF)
# ==============================================================================

# Attiva la macro _DEBUG_ nel codice C++
set(_DEBUG_ OFF CACHE BOOL "Attiva la macro _DEBUG_" FORCE)

# Attiva la macro _DEPLOY_ nel codice C++
set(_DEPLOY_ ON CACHE BOOL "Attiva la macro _DEPLOY_" FORCE)

# Attiva la macro _KIOSK_ nel codice C++ (controllo chiusura / funzionalità demo)
set(_KIOSK_ OFF CACHE BOOL "Attiva la macro _KIOSK_" FORCE)

# ==============================================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_options(/MP)
    add_link_options(/INCREMENTAL)
    set(CMAKE_EXE_LINKER_FLAGS_DEBUG "${CMAKE_EXE_LINKER_FLAGS_DEBUG} /DEBUG:FASTLINK")
    set(CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "${CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO} /DEBUG:FASTLINK")
endif()

find_package(Qt5 COMPONENTS Core Gui Widgets Svg Network Sql Concurrent REQUIRED)
find_package(PostgreSQL REQUIRED)

find_package(Coin CONFIG REQUIRED)
find_package(SoQt CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(lunasvg CONFIG REQUIRED)

set(PROJECT_SOURCES
    "main.cpp"
    "TFormMain.cpp"
    "TFormInfo.cpp"
    "TFormTest.cpp"
    "TFormMaas.cpp"
    "T3DViewer.cpp"
    "geoxf.cpp"
    "dem.cpp"
    "shapes.cpp"
    "utils.cpp"
    "TDataBanker.cpp"
    "layers.cpp"
    "TFormNarrator.cpp"
    "TNeuralSinger.cpp"
    "TNeuralSpeaker.cpp"
    "TFormSpeaker.cpp"

    "TFormMain.h"
    "TFormInfo.h"
    "TFormTest.h"
    "TFormMaas.h"
    "T3DViewer.h"
    "TFormNarrator.h"
    "TNeuralSinger.h"
    "TNeuralSpeaker.h"
    "TFormSpeaker.h"
    "geoxf.h"
    "dem.h"
    "shapes.h"
    "utils.h"
    "TDataBanker.h"
    "feature_tags.h"
    "layers.h"
    "fontregistry.h"

    "TFormMain.ui"
    "TFormTest.ui"
    "TFormMaas.ui"
    "TFormNarrator.ui"
)

add_executable(${PROJECT_NAME} ${PROJECT_SOURCES})

set_target_properties(${PROJECT_NAME}
    PROPERTIES
        WIN32_EXECUTABLE TRUE
        AUTOUIC_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}"
        AUTOUIC_OPTIONS "-a" 
)

target_compile_definitions(${PROJECT_NAME}
    PRIVATE
        SOQT_DLL
        COIN_DLL
        NOMINMAX
        WIN32_LEAN_AND_MEAN
        $<$<BOOL:${_DEBUG_}>:_DEBUG_>
        $<$<BOOL:${_DEPLOY_}>:_DEPLOY_>
        $<$<BOOL:${_KIOSK_}>:_KIOSK_>
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        "D:/vcpkg/installed/x64-windows/include"
)

target_link_directories(${PROJECT_NAME} PRIVATE 
    "D:/vcpkg/installed/x64-windows/lib"
    "D:/vcpkg/installed/x64-windows/debug/lib"
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        Qt5::Core
        Qt5::Gui
        Qt5::Widgets
        Qt5::Svg
        Qt5::Network
        Qt5::Sql
        Qt5::Concurrent
        Coin::Coin 
        SoQt::SoQt 
        lunasvg::lunasvg
        PostgreSQL::PostgreSQL
        "D:/vcpkg/installed/x64-windows/lib/onnxruntime.lib"
        winmm
        sapi
        ole32
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>
        "${CMAKE_CURRENT_BINARY_DIR}"
    COMMAND_EXPAND_LISTS

    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "D:/vcpkg/installed/x64-windows/$<IF:$<CONFIG:Debug>,debug/bin/onnxruntime.dll,bin/onnxruntime.dll>"
        "${CMAKE_CURRENT_BINARY_DIR}"

    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        "D:/vcpkg/installed/x64-windows/$<IF:$<CONFIG:Debug>,debug/plugins/platforms,plugins/platforms>"
        "${CMAKE_CURRENT_BINARY_DIR}/platforms"

    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
        "D:/vcpkg/installed/x64-windows/$<IF:$<CONFIG:Debug>,debug/plugins/sqldrivers,plugins/sqldrivers>"
        "${CMAKE_CURRENT_BINARY_DIR}/sqldrivers"
)

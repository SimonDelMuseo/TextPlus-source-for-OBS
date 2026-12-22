cmake_minimum_required(VERSION 3.22)
project(Text-Plus)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

if (MSVC)
    add_compile_options(/permissive- /Zc:__cplusplus /utf-8)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /Zi")
    set(CMAKE_SHARED_LINKER_FLAGS_RELEASE
        "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
endif()

set(OBS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../obs-studio-33" CACHE PATH
    "Codigo fuente de OBS Studio")
set(OBS_BUILD "${OBS_PATH}/build_x64" CACHE PATH
    "Directorio build de OBS Studio")
set(QT6_PATH "C:/Qt/6.11.1/msvc2022_64" CACHE PATH
    "Instalacion de Qt6 (carpeta msvc2022_64)")

set(CMAKE_PREFIX_PATH "${QT6_PATH}")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg)

add_library(libobs SHARED IMPORTED)
set_target_properties(libobs PROPERTIES
    IMPORTED_LOCATION "${OBS_BUILD}/libobs/Release/obs.dll"
    IMPORTED_IMPLIB   "${OBS_BUILD}/libobs/Release/obs.lib"
    INTERFACE_INCLUDE_DIRECTORIES
        "${OBS_PATH}/libobs;${OBS_BUILD}/libobs")

add_library(obs-frontend-api SHARED IMPORTED)
set_target_properties(obs-frontend-api PROPERTIES
    IMPORTED_LOCATION "${OBS_BUILD}/frontend/api/Release/obs-frontend-api.dll"
    IMPORTED_IMPLIB   "${OBS_BUILD}/frontend/api/Release/obs-frontend-api.lib"
    INTERFACE_INCLUDE_DIRECTORIES
        "${OBS_PATH}/frontend/api;${OBS_BUILD}/frontend/api;${OBS_BUILD}/config")

add_library(TextPlus SHARED
    plugin.cpp

    text-source.cpp
    text-source.hpp

    text-edit-dialog.cpp
    text-edit-dialog.hpp
    edit-bar.cpp
    edit-bar.hpp
    menu-context.cpp
    menu-context.hpp
    special-chars-dialog.cpp
    special-chars-dialog.hpp

    resources.qrc
)

set_target_properties(TextPlus PROPERTIES
    OUTPUT_NAME "Text+")

target_include_directories(TextPlus PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(TextPlus PRIVATE
    libobs
    obs-frontend-api
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Svg
)

set(OBS_INSTALL_PATH "C:/Program Files/obs-studio" CACHE PATH
    "Carpeta de instalacion de OBS Studio")
if (CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${OBS_INSTALL_PATH}" CACHE PATH
        "Prefijo de instalacion" FORCE)
endif()

install(TARGETS TextPlus
    RUNTIME DESTINATION "plugins/Text+"
    LIBRARY DESTINATION "plugins/Text+"
    ARCHIVE DESTINATION "lib")

install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/locale"
        DESTINATION "plugins/Text+/data")

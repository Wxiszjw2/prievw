# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.16)

project(cutefish-preview VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(CutefishToolkit REQUIRED)
find_package(CutefishFiles REQUIRED)
find_package(CutefishPdf REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(Png REQUIRED IMPORTED_TARGET libpng)
pkg_check_modules(Zip REQUIRED IMPORTED_TARGET libzip)
pkg_check_modules(Xml2 REQUIRED IMPORTED_TARGET libxml-2.0)
pkg_check_modules(Cairo REQUIRED IMPORTED_TARGET cairo cairo-pdf cairo-ft)
pkg_check_modules(Fontconfig REQUIRED IMPORTED_TARGET fontconfig)
pkg_check_modules(Mpv REQUIRED IMPORTED_TARGET mpv>=2.0)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

add_library(preview-core STATIC
    src/docconverter.cpp
    src/imagesequence.cpp
    src/pdfdocument.cpp
    src/pdfworker.cpp
    src/previewsettings.cpp
    src/rotation.cpp
    src/syntax.cpp
    src/turnsaver.cpp
    ../video-player/src/languages.cpp
    ../video-player/src/mpvlibrary.cpp
    ../video-player/src/mpvnode.cpp
    ../video-player/src/player.cpp
    ../video-player/src/softwarevideo.cpp
    ../video-player/src/thumbnailer.cpp
    ../video-player/src/tracks.cpp
    ../video-player/src/urls.cpp
)
target_include_directories(preview-core PUBLIC
    src
    ${PROJECT_SOURCE_DIR}/../video-player/src
    ${Mpv_INCLUDE_DIRS}
)
find_package(Threads REQUIRED)
target_link_libraries(preview-core PUBLIC
    Cutefish::Toolkit
    Cutefish::Pdf
    Threads::Threads
    PRIVATE
    PkgConfig::Png
    PkgConfig::Zip
    PkgConfig::Xml2
    PkgConfig::Cairo
    PkgConfig::Fontconfig
    PkgConfig::ICU
    ${CMAKE_DL_LIBS}
)

# The glyphs, built in.
file(GLOB PREVIEW_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(PREVIEW_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" PREVIEW_ICON_LIST "${PREVIEW_ICONS}")
add_custom_command(OUTPUT ${PREVIEW_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${PREVIEW_EMBEDDED}
            -DFILES=${PREVIEW_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${PREVIEW_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(preview-ui STATIC
    src/application.cpp
    src/views/cards.cpp
    src/views/codepage.cpp
    src/views/codeview.cpp
    src/views/floatingpanel.cpp
    src/views/gallerydrawer.cpp
    src/views/imagepage.cpp
    src/views/passworddialog.cpp
    src/views/pdfpage.cpp
    src/views/pdfview.cpp
    src/views/previewmenus.cpp
    src/views/previewroot.cpp
    src/views/previewwindow.cpp
    src/views/shortcutsdialog.cpp
    src/views/sidebar.cpp
    src/views/videopage.cpp
    src/views/welcomepage.cpp
    ${PREVIEW_EMBEDDED}
)
target_include_directories(preview-ui PUBLIC src src/views)
target_link_libraries(preview-ui PUBLIC preview-core Cutefish::Toolkit Cutefish::Files)

add_executable(${PROJECT_NAME} src/main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE PREVIEW_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE preview-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

cutefish_add_translations(cutefish-preview SOURCES src DESKTOP_FILES cutefish-preview.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/cutefish-preview.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/miyoru-preview.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

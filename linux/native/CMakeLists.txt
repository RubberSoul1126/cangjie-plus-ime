cmake_minimum_required(VERSION 3.16)
project(fcitx5-cangjie-plus VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
find_package(Fcitx5Core REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(RIME REQUIRED IMPORTED_TARGET rime)

set(CANGJIE_PLUS_ENGINE_DIR "${CMAKE_INSTALL_FULL_LIBEXECDIR}" CACHE PATH "Directory for cangjie-plus-engine")
set(CANGJIE_PLUS_SHARED_DIR "${CMAKE_INSTALL_FULL_DATADIR}/cangjie-plus/rime" CACHE PATH "Shared Rime data directory")
set(CANGJIE_PLUS_ENGINE_PATH "${CANGJIE_PLUS_ENGINE_DIR}/cangjie-plus-engine")

# 1. Isolated Rime background engine (links librime, does NOT touch fcitx5-rime)
add_executable(cangjie-plus-engine engine.cpp protocol.h)
target_compile_options(cangjie-plus-engine PRIVATE -Wall -Wextra)
target_compile_definitions(cangjie-plus-engine PRIVATE
    CANGJIE_PLUS_SHARED_DIR="${CANGJIE_PLUS_SHARED_DIR}"
)
target_link_libraries(cangjie-plus-engine PRIVATE PkgConfig::RIME)

# 2. Thin Fcitx5 addon (does NOT link librime; zero singleton collision with fcitx5-rime)
add_library(cangjieplus MODULE addon.cpp protocol.h)
set_target_properties(cangjieplus PROPERTIES PREFIX "")
target_compile_options(cangjieplus PRIVATE -Wall -Wextra)
target_compile_definitions(cangjieplus PRIVATE
    CANGJIE_PLUS_ENGINE_PATH="${CANGJIE_PLUS_ENGINE_PATH}"
)
target_link_libraries(cangjieplus PRIVATE Fcitx5::Core)

install(TARGETS cangjie-plus-engine
    RUNTIME DESTINATION "${CMAKE_INSTALL_LIBEXECDIR}"
)
install(TARGETS cangjieplus
    DESTINATION "${FCITX_INSTALL_ADDONDIR}"
)

# Fcitx5 addon & inputmethod descriptors
install(FILES data/cangjieplus.conf
    DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon"
)
install(FILES data/cangjie-plus.conf
    DESTINATION "${FCITX_INSTALL_PKGDATADIR}/inputmethod"
)

# Scalable vector icons (brand + mode indicators)
install(FILES
    icons/fcitx-cangjie-plus.svg
    icons/fcitx-cangjie-plus-zh.svg
    icons/fcitx-cangjie-plus-en.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
)
install(FILES
    icons/fcitx-cangjie-plus.svg
    icons/fcitx-cangjie-plus-zh.svg
    icons/fcitx-cangjie-plus-en.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/status"
)

# Matching Fcitx5 ClassicUI dark themes (5 palettes + dark alias)
install(DIRECTORY
    theme/cangjie-plus-indigo
    theme/cangjie-plus-amber-sky
    theme/cangjie-plus-amber-sage
    theme/cangjie-plus-navy
    theme/cangjie-plus-teal
    theme/cangjie-plus-dark
    DESTINATION "${CMAKE_INSTALL_DATADIR}/fcitx5/themes"
)

# Theme helper script
install(PROGRAMS apply-theme.sh
    DESTINATION "${CMAKE_INSTALL_DATADIR}/cangjie-plus"
)

# Self-contained Cangjie+ Rime scheme + base presets + opencc
set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
install(DIRECTORY "${REPO_ROOT}/linux/rime/"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/cangjie-plus/rime"
    PATTERN "cangjie.custom.yaml" EXCLUDE
)
# Generate rime.lua-backed cangjie.custom.yaml so older librime-lua (Ubuntu 22.04) also works cleanly.
file(READ "${REPO_ROOT}/linux/rime/cangjie.custom.yaml" CANGJIE_CUSTOM_YAML)
string(REPLACE "@*" "@" CANGJIE_CUSTOM_YAML "${CANGJIE_CUSTOM_YAML}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cangjie.custom.yaml" "${CANGJIE_CUSTOM_YAML}")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/cangjie.custom.yaml"
    "${CMAKE_CURRENT_SOURCE_DIR}/rime.lua"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/cangjie-plus/rime"
)
install(FILES
    "${REPO_ROOT}/third_party/weasel-data/data/default.yaml"
    "${REPO_ROOT}/third_party/weasel-data/data/essay.txt"
    "${REPO_ROOT}/third_party/weasel-data/data/key_bindings.yaml"
    "${REPO_ROOT}/third_party/weasel-data/data/punctuation.yaml"
    "${REPO_ROOT}/third_party/weasel-data/data/symbols.yaml"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/cangjie-plus/rime"
)
install(DIRECTORY "${REPO_ROOT}/third_party/weasel-data/data/opencc"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/cangjie-plus/rime"
)

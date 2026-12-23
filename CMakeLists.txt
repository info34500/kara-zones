cmake_minimum_required(VERSION 3.16)
project(kara-zones VERSION 1.0.0)

set(QT_MIN_VERSION "6.6.0")
set(KF_MIN_VERSION "6.0.0")

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Gui DBus Quick Widgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS CoreAddons Config ConfigWidgets KCMUtils I18n WindowSystem)
find_package(KWin REQUIRED)

# scripts/thirds.js, built into both plugins
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/scripts/thirds.js THIRDS_JS)
configure_file(src/thirdsscript.h.in ${CMAKE_CURRENT_BINARY_DIR}/thirdsscript.h @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS scripts/thirds.js)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

# The effect
set(effect_SRCS src/karazones.cpp)
kconfig_add_kcfg_files(effect_SRCS src/zonessettings.kcfgc)
kcoreaddons_add_plugin(kwin_karazones
    SOURCES ${effect_SRCS}
    INSTALL_NAMESPACE "kwin/effects/plugins"
)
target_link_libraries(kwin_karazones PRIVATE KWin::kwin Qt6::Core Qt6::Gui Qt6::DBus KF6::CoreAddons KF6::ConfigCore KF6::ConfigGui)

# Its settings (Configure button in System Settings → Desktop Effects)
set(config_SRCS src/config/karazones_config.cpp)
ki18n_wrap_ui(config_SRCS src/config/karazones_config.ui)
kconfig_add_kcfg_files(config_SRCS src/zonessettings.kcfgc)
kcoreaddons_add_plugin(kwin_karazones_config
    SOURCES ${config_SRCS}
    INSTALL_NAMESPACE "kwin/effects/configs"
)
target_compile_definitions(kwin_karazones_config PRIVATE -DTRANSLATION_DOMAIN=\"kwin_karazones\")
target_link_libraries(kwin_karazones_config PRIVATE KF6::KCMUtils KF6::ConfigCore KF6::ConfigGui KF6::CoreAddons KF6::I18n Qt6::DBus Qt6::Widgets)

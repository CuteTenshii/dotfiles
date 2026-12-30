cmake_minimum_required(VERSION 3.21)
project(waybar-popup LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS DBus Network Widgets)
find_package(LayerShellQt REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse libpulse-mainloop-glib)
qt_standard_project_setup()

add_executable(waybar-popup
  src/audio.cpp src/audio.h
  src/audio_card.cpp src/audio_card.h
  src/main.cpp
  src/media_card.cpp src/media_card.h
  src/players.cpp src/players.h
  src/popup.cpp src/popup.h
  src/widgets.cpp src/widgets.h
)
target_link_libraries(waybar-popup PRIVATE
  LayerShellQt::Interface
  PkgConfig::PULSE
  Qt6::DBus
  Qt6::Network
  Qt6::Widgets
)
target_compile_options(waybar-popup PRIVATE -Wall -Wextra)
install(TARGETS waybar-popup)

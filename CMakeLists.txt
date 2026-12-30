cmake_minimum_required(VERSION 3.21)
project(boared LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Concurrent Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB boared_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM boared_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(boared_core STATIC ${boared_sources})
target_include_directories(boared_core PUBLIC src)
target_link_libraries(boared_core PUBLIC
  Qt6::Core Qt6::Concurrent Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(boared_core PUBLIC -Wall -Wextra)

add_executable(boared src/main.cpp src/resources.qrc)
target_link_libraries(boared PRIVATE boared_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(boared_tests tests/boared_tests.cpp src/resources.qrc)
target_link_libraries(boared_tests PRIVATE boared_core Qt6::Test)
add_test(NAME boared_tests COMMAND boared_tests)
set_tests_properties(boared_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS boared RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/boared.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/boared.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/boared)
install(FILES share/boared.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
add_test(NAME boared_cli COMMAND ${CMAKE_COMMAND} -DAPP=$<TARGET_FILE:boared>
  -DICON=${CMAKE_CURRENT_SOURCE_DIR}/share/boared.svg -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli.cmake)

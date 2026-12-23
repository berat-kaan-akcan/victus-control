cmake_minimum_required(VERSION 3.28)
project(victus-kontrol VERSION 0.20.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui DBus Qml Quick QuickControls2 Svg Test Widgets)
include(GNUInstallDirs)
qt_standard_project_setup(REQUIRES 6.8)
add_compile_options(-Wall -Wextra)

add_library(victuscore STATIC
  src/core/telemetry.h src/core/telemetry.cpp
  src/core/memory.h src/core/memory.cpp
  src/core/memorylimits.h src/core/memorylimits.cpp
  src/core/powerlimit.h src/core/powerlimit.cpp
  src/core/games.h src/core/games.cpp
  src/core/settings.h src/core/settings.cpp
  src/core/profiles.h src/core/profiles.cpp
  src/core/fancontrol.h src/core/fancontrol.cpp src/core/sysfs.h
  src/core/battery.h src/core/battery.cpp
  src/core/gpuwatch.h src/core/gpuwatch.cpp
  src/core/ssd.h src/core/ssd.cpp
  src/core/warnings.h src/core/warnings.cpp
  src/core/intelapps.h src/core/intelapps.cpp
  src/core/charge.h src/core/charge.cpp
  src/core/keyboard.h src/core/keyboard.cpp
  src/core/lighteffect.h src/core/lighteffect.cpp
  src/core/updates.h src/core/updates.cpp
  src/core/sourcemodes.h src/core/sourcemodes.cpp)
target_include_directories(victuscore PUBLIC src/core)
target_link_libraries(victuscore PUBLIC Qt6::Core)
add_library(victusdisks STATIC src/core/disks.h src/core/disks.cpp)
target_link_libraries(victusdisks PUBLIC victuscore Qt6::DBus)

if(EXISTS ${CMAKE_SOURCE_DIR}/src/app/main.cpp)
  add_subdirectory(src/app)
endif()

add_subdirectory(src/daemon)
add_subdirectory(src/agent)
add_subdirectory(src/tray)
add_subdirectory(src/key)

install(FILES packaging/victusd.service DESTINATION lib/systemd/system)
install(FILES packaging/org.victuskontrol.Daemon.conf DESTINATION share/dbus-1/system.d)
install(FILES packaging/org.victuskontrol.policy DESTINATION share/polkit-1/actions)
install(FILES packaging/victus-kontrol.desktop DESTINATION share/applications)
install(FILES packaging/victus-memory.service packaging/victus-tray.service DESTINATION lib/systemd/user)
install(TARGETS victusd victus-memory victus-tray victus-key DESTINATION lib/victus-kontrol)

include(CTest)
if(NOT BUILD_TESTING)
  return()
endif()
add_test(NAME daemon COMMAND dbus-run-session -- ${CMAKE_SOURCE_DIR}/tests/test_daemon.sh $<TARGET_FILE:victusd>)
add_test(NAME memory_watch COMMAND dbus-run-session --config-file=${CMAKE_SOURCE_DIR}/tests/bus.conf -- ${CMAKE_SOURCE_DIR}/tests/test_memory_watch.sh $<TARGET_FILE:victus-memory>)
add_test(NAME game_mode COMMAND dbus-run-session --config-file=${CMAKE_SOURCE_DIR}/tests/bus.conf -- ${CMAKE_SOURCE_DIR}/tests/test_game_mode.sh $<TARGET_FILE:victus-memory> $<TARGET_FILE:victusd>)
add_test(NAME warnings_live COMMAND dbus-run-session --config-file=${CMAKE_SOURCE_DIR}/tests/bus.conf -- ${CMAKE_SOURCE_DIR}/tests/test_warnings.sh $<TARGET_FILE:victus-memory>)
add_test(NAME key COMMAND dbus-run-session --config-file=${CMAKE_SOURCE_DIR}/tests/bus.conf -- ${CMAKE_SOURCE_DIR}/tests/test_key.sh $<TARGET_FILE:victus-key> $<TARGET_FILE:victusd>)
add_executable(test_tray tests/test_tray.cpp tests/fixture.h)
target_link_libraries(test_tray PRIVATE victustrayparts Qt6::Test)
add_test(NAME tray COMMAND dbus-run-session --config-file=${CMAKE_SOURCE_DIR}/tests/bus.conf -- $<TARGET_FILE:test_tray>)
set_tests_properties(tray PROPERTIES ENVIRONMENT "VICTUSD=$<TARGET_FILE:victusd>;QT_QPA_PLATFORM=offscreen")
foreach(name telemetry memory settings profiles fancontrol sourcemodes charge keyboard lighteffect memorylimits updates games powerlimit battery gpuwatch intelapps warnings ssd)
  add_executable(test_${name} tests/test_${name}.cpp tests/fixture.h)
  target_link_libraries(test_${name} PRIVATE victuscore Qt6::Test)
  add_test(NAME ${name} COMMAND test_${name})
endforeach()

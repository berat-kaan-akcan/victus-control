find_package(PkgConfig REQUIRED)
pkg_check_modules(SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
qt_add_executable(victusd main.cpp daemon.h daemon.cpp)
target_link_libraries(victusd PRIVATE victuscore Qt6::DBus PkgConfig::SYSTEMD)

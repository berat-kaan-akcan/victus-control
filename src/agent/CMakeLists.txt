qt_add_executable(victus-memory main.cpp gamemode.h gamemode.cpp)
target_link_libraries(victus-memory PRIVATE victuscore Qt6::DBus)

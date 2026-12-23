qt_add_executable(victus-key main.cpp)
target_link_libraries(victus-key PRIVATE victuscore Qt6::DBus)

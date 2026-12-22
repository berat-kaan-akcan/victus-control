qt_add_library(victustrayparts STATIC tray.h tray.cpp badge.h badge.cpp)
target_include_directories(victustrayparts PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(victustrayparts PUBLIC victuscore Qt6::DBus Qt6::Widgets Qt6::Svg)
qt_add_resources(victustrayparts tray PREFIX /tray BASE ${CMAKE_SOURCE_DIR}/src/app
  FILES ${CMAKE_SOURCE_DIR}/src/app/victus-kontrol.svg)
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/app/fonts/Saira.ttf PROPERTIES QT_RESOURCE_ALIAS Saira.ttf)
qt_add_resources(victustrayparts trayfont PREFIX /tray FILES ${CMAKE_SOURCE_DIR}/src/app/fonts/Saira.ttf)
qt_add_executable(victus-tray main.cpp)
target_link_libraries(victus-tray PRIVATE victustrayparts)

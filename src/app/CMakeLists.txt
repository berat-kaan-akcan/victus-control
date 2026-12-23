set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_library(victusui STATIC)
qt_add_qml_module(victusui
  URI VictusKontrol
  VERSION 1.0
  OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/VictusKontrol
  SOURCES backend.h backend.cpp hotkey.h hotkey.cpp updater.h updater.cpp ui.h ui.cpp
  RESOURCES fonts/Saira.ttf victus-kontrol.svg
  QML_FILES
    qml/Theme.qml qml/Main.qml
    qml/OverviewPage.qml qml/ProfilesPage.qml qml/FansPage.qml qml/KeyboardPage.qml qml/BatteryPage.qml
    qml/MemoryPage.qml qml/DiskPage.qml qml/GamesPage.qml qml/PowerPage.qml qml/GraphicsPage.qml qml/DriversPage.qml qml/WarningsPage.qml qml/SettingsPage.qml
    qml/PageFrame.qml qml/Columns.qml qml/Stack.qml qml/Scroller.qml qml/Txt.qml qml/Icon.qml qml/Notice.qml qml/Panel.qml qml/Tip.qml
    qml/Segmented.qml qml/Toggle.qml qml/Stepper.qml qml/SettingRow.qml qml/ChargeSettings.qml
    qml/FanDial.qml qml/Sparkline.qml qml/TimeChart.qml qml/CurveEditor.qml qml/Meter.qml qml/Fact.qml
    qml/KeyboardPreview.qml qml/ColorPicker.qml qml/TextButton.qml qml/CheckMark.qml)
target_include_directories(victusui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(victusui PUBLIC victusdisks Qt6::Gui Qt6::DBus Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Svg)

qt_add_executable(victus-kontrol main.cpp)
target_link_libraries(victus-kontrol PRIVATE victusui victusuiplugin)
install(TARGETS victus-kontrol DESTINATION bin)
install(FILES victus-kontrol.svg DESTINATION share/icons/hicolor/scalable/apps)
install(FILES fonts/OFL.txt DESTINATION share/licenses/victus-kontrol RENAME Saira-OFL.txt)

# Opens every page, fails on any QML warning and saves a screenshot of each.
qt_add_executable(render_pages EXCLUDE_FROM_ALL ${CMAKE_SOURCE_DIR}/tests/render_pages.cpp)
target_link_libraries(render_pages PRIVATE victusui victusuiplugin Qt6::Test)

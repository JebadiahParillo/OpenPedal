# Seam B: the Configurator core, tested with Qt Test.

# The rest of the Controller core, so tests can talk to a real Controller
# through an in-memory Pedal link (protocol parity, end to end).
file(GLOB CONTROLLER_SOURCES CONFIGURE_DEPENDS ${FIRMWARE_CORE_DIR}/*.cpp)
list(REMOVE_ITEM CONTROLLER_SOURCES
    ${FIRMWARE_CORE_DIR}/Config.cpp ${FIRMWARE_CORE_DIR}/Base64.cpp
    ${FIRMWARE_CORE_DIR}/ChunkFramer.cpp ${FIRMWARE_CORE_DIR}/UsLayout.cpp)  # in pedal_document
add_library(controller_core STATIC ${CONTROLLER_SOURCES})
target_link_libraries(controller_core PUBLIC pedal_document)

function(configurator_test name)
    qt_add_executable(${name} ${name}.cpp ${ARGN})
    # Console binaries, so test output reaches the terminal on Windows.
    set_target_properties(${name} PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(${name} PRIVATE configurator_core Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

# Against a scripted fake Pedal link.
configurator_test(tst_pedalsession FakePedalLink.h FakeSessionTimer.h)
# Against the real Controller core behind an in-memory link.
configurator_test(tst_controllerparity ControllerLink.h VirtualController.h)
target_link_libraries(tst_controllerparity PRIVATE controller_core)
# The Profile and Action editor, against the real Controller core.
configurator_test(tst_profileeditor ControllerLink.h VirtualController.h)
target_link_libraries(tst_profileeditor PRIVATE controller_core)
# The app's Action editor QML, on a session with the real Controller core. It
# draws nowhere, so it needs no screen.
configurator_test(tst_actioneditor ControllerLink.h VirtualController.h)
target_link_libraries(tst_actioneditor PRIVATE controller_core Qt6::Quick Qt6::QuickControls2)
target_compile_definitions(tst_actioneditor PRIVATE
    QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../src/app")
set_tests_properties(tst_actioneditor PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
# The global settings and Forget pairing, against the real Controller core.
configurator_test(tst_settings ControllerLink.h VirtualController.h FakePedalLink.h
    FakeSessionTimer.h)
target_link_libraries(tst_settings PRIVATE controller_core)
# The same, over the BLE chunk framing at both ends.
configurator_test(tst_bleparity BleControllerLink.h VirtualController.h FakeSessionTimer.h)
target_link_libraries(tst_bleparity PRIVATE controller_core)
# The BLE link's chunk framing, against a fake GATT channel.
configurator_test(tst_chunkedlink FakeChunkLink.h)
# Choosing Bluetooth or USB.
configurator_test(tst_switchablelink FakePedalLink.h)
# Automatic switching, against a scripted Foreground program.
configurator_test(tst_profileswitcher FakePedalLink.h FakeSessionTimer.h
    ScriptedForegroundProgram.h)
# Staying connected and the low-battery warning, for the tray.
configurator_test(tst_tray FakePedalLink.h FakeSessionTimer.h)
configurator_test(tst_keynames)
configurator_test(tst_steamlibrary FakeFileSystem.h)
# The app's Filesystem root adapter, against a fixture tree on disk.
configurator_test(tst_localfilesystem
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/LocalFileSystem.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/LocalFileSystem.cpp)
target_include_directories(tst_localfilesystem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src/app)
# The app's Windows adapters: the foreground watcher's process lookup and
# the start-with-Windows Run entry (in a throwaway registry key).
configurator_test(tst_windowsadapters
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/Win32ForegroundProgram.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/Win32ForegroundProgram.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/StartWithWindows.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/StartWithWindows.cpp)
target_include_directories(tst_windowsadapters PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src/app)

# Seam B: the Configurator core, tested with Qt Test.

# The rest of the Controller core, so tests can talk to a real Controller
# through an in-memory Pedal link (protocol parity, end to end).
file(GLOB CONTROLLER_SOURCES CONFIGURE_DEPENDS ${FIRMWARE_CORE_DIR}/*.cpp)
list(REMOVE_ITEM CONTROLLER_SOURCES
    ${FIRMWARE_CORE_DIR}/Config.cpp ${FIRMWARE_CORE_DIR}/Base64.cpp)  # in pedal_document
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
configurator_test(tst_pedalsession FakePedalLink.h)
# Against the real Controller core behind an in-memory link.
configurator_test(tst_controllerparity ControllerLink.h)
target_link_libraries(tst_controllerparity PRIVATE controller_core)
configurator_test(tst_keynames)
configurator_test(tst_steamlibrary FakeFileSystem.h)
# The app's Filesystem root adapter, against a fixture tree on disk.
configurator_test(tst_localfilesystem
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/LocalFileSystem.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/app/LocalFileSystem.cpp)
target_include_directories(tst_localfilesystem PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src/app)

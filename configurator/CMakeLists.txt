cmake_minimum_required(VERSION 3.21)
project(MacroPedalConfigurator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 SerialPort Bluetooth Concurrent Test)

qt_standard_project_setup(REQUIRES 6.8)

# --- The firmware's portable core, compiled in so both sides agree ----------
set(FIRMWARE_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../firmware/MacroPedal/src/core)

# The configuration document (codec, validation and base64) and the BLE
# chunk framing. The Configurator
# uses the Controller's own code so encoding and validation never drift.
add_library(pedal_document STATIC
    ${FIRMWARE_CORE_DIR}/Config.cpp
    ${FIRMWARE_CORE_DIR}/Base64.cpp
    ${FIRMWARE_CORE_DIR}/ChunkFramer.cpp
)
# Quote-only include path, so the firmware's Time.h can't shadow the system
# <time.h> on Windows' case-insensitive file system.
target_compile_options(pedal_document PUBLIC "-iquote${FIRMWARE_CORE_DIR}")

# --- Configurator core: no QML, no OS calls; depends only on ports ----------
add_library(configurator_core STATIC
    src/core/PedalLink.h
    src/core/PedalLink.cpp
    src/core/ChunkedPedalLink.h
    src/core/ChunkedPedalLink.cpp
    src/core/SwitchablePedalLink.h
    src/core/SwitchablePedalLink.cpp
    src/core/PedalSession.h
    src/core/SessionTimer.h
    src/core/PedalSession.cpp
    src/core/KeyNames.h
    src/core/KeyNames.cpp
    src/core/FileSystem.h
    src/core/SteamLibrary.h
    src/core/SteamLibrary.cpp
)
target_include_directories(configurator_core PUBLIC src/core)
target_link_libraries(configurator_core PUBLIC Qt6::Core pedal_document)

# --- Tests (Seam B) ---------------------------------------------------------
enable_testing()
add_subdirectory(tests)

# --- The app: QSerialPort adapter and QML UI ---------------------------------
add_subdirectory(src/app)

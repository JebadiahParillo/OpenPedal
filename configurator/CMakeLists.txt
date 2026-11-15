cmake_minimum_required(VERSION 3.21)
project(MacroPedalConfigurator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 SerialPort Bluetooth Concurrent Network Widgets Test)

qt_standard_project_setup(REQUIRES 6.8)

# --- The firmware's portable core, compiled in so both sides agree ----------
set(FIRMWARE_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../firmware/MacroPedal/src/core)

# The configuration document (codec, validation and base64), the BLE
# chunk framing and the US layout text steps are typed with. The Configurator
# uses the Controller's own code so encoding and validation never drift.
add_library(pedal_document STATIC
    ${FIRMWARE_CORE_DIR}/Config.cpp
    ${FIRMWARE_CORE_DIR}/Base64.cpp
    ${FIRMWARE_CORE_DIR}/ChunkFramer.cpp
    ${FIRMWARE_CORE_DIR}/UsLayout.cpp  # what a text step can type
)
# The firmware's Time.h must not shadow the system <time.h> on Windows'
# case-insensitive file system.
if(MSVC)
    # MSVC has no quote-only include path. Expose every firmware header except
    # Time.h through forwarding headers; the firmware sources still find Time.h
    # next to themselves, since MSVC searches the including file's folder first.
    set(FIRMWARE_FORWARD_DIR ${CMAKE_CURRENT_BINARY_DIR}/firmware_core_include)
    file(GLOB FIRMWARE_HEADERS CONFIGURE_DEPENDS ${FIRMWARE_CORE_DIR}/*.h)
    foreach(header IN LISTS FIRMWARE_HEADERS)
        get_filename_component(header_name ${header} NAME)
        if(NOT header_name STREQUAL "Time.h")
            file(CONFIGURE OUTPUT ${FIRMWARE_FORWARD_DIR}/${header_name}
                 CONTENT "#include \"${header}\"\n" @ONLY)
        endif()
    endforeach()
    target_include_directories(pedal_document PUBLIC ${FIRMWARE_FORWARD_DIR})
else()
    # Quote-only include path (GCC and Clang).
    target_compile_options(pedal_document PUBLIC "-iquote${FIRMWARE_CORE_DIR}")
endif()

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
    src/core/ActionMaps.h
    src/core/ActionMaps.cpp
    src/core/ProfileEdits.h
    src/core/ProfileEdits.cpp
    src/core/FileSystem.h
    src/core/SteamLibrary.h
    src/core/SteamLibrary.cpp
    src/core/ForegroundProgram.h
    src/core/GameMatch.h
    src/core/GameMatch.cpp
    src/core/ProfileSwitcher.h
    src/core/ProfileSwitcher.cpp
    src/core/AutoConnect.h
    src/core/AutoConnect.cpp
    src/core/LowBatteryAlert.h
)
target_include_directories(configurator_core PUBLIC src/core)
target_link_libraries(configurator_core PUBLIC Qt6::Core pedal_document)

# --- Tests (Seam B) ---------------------------------------------------------
enable_testing()
add_subdirectory(tests)

# --- The app: QSerialPort adapter and QML UI ---------------------------------
add_subdirectory(src/app)

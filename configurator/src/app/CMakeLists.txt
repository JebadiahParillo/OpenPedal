qt_add_executable(MacroPedalConfigurator
    main.cpp
    QmlTypes.h
    UsbSerialLink.h
    UsbSerialLink.cpp
    BluetoothLink.h
    BluetoothLink.cpp
    PedalConnection.h
    LocalFileSystem.h
    LocalFileSystem.cpp
    GameLibrary.h
    GameLibrary.cpp
    Win32ForegroundProgram.h
    Win32ForegroundProgram.cpp
    StartWithWindows.h
    StartWithWindows.cpp
    TrayIcon.h
    TrayIcon.cpp
)

qt_add_qml_module(MacroPedalConfigurator
    URI MacroPedal
    QML_FILES
        Main.qml
        ConnectionBar.qml
        StatusPanel.qml
        ProfileList.qml
        ProfileEditor.qml
        ActionEditor.qml
        ShortcutPicker.qml
        SequenceEditor.qml
        GameMatchEditor.qml
        GamePicker.qml
        SettingsPanel.qml
)

target_link_libraries(MacroPedalConfigurator PRIVATE
    configurator_core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::SerialPort
    Qt6::Bluetooth
    Qt6::Concurrent
    Qt6::Network
    Qt6::Widgets
)

qt_add_executable(MacroPedalConfigurator
    main.cpp
    QmlTypes.h
    UsbSerialLink.h
    UsbSerialLink.cpp
    LocalFileSystem.h
    LocalFileSystem.cpp
    GameLibrary.h
    GameLibrary.cpp
)

qt_add_qml_module(MacroPedalConfigurator
    URI MacroPedal
    QML_FILES
        Main.qml
        ConnectionBar.qml
        ProfileList.qml
        TapShortcutEditor.qml
        GameMatchEditor.qml
        GamePicker.qml
)

target_link_libraries(MacroPedalConfigurator PRIVATE
    configurator_core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::SerialPort
    Qt6::Concurrent
)

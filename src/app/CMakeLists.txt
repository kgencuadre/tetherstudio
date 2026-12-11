# Interfaz Qt Quick. La lógica que se prueba vive en tetherstudio_ui (C++);
# QML solo presenta.

add_library(tetherstudio_ui STATIC
    AppController.cpp AppController.h AppControllerKeys.h
    AppControllerCamera.cpp AppControllerSession.cpp AppControllerLibrary.cpp AppControllerPrefs.cpp
    AppControllerExport.cpp AppControllerDiagnostics.cpp
    PhotoModel.cpp PhotoModelSelection.cpp PhotoModel.h
    SessionListModel.cpp SessionListModel.h
    PhotoImageProvider.cpp PhotoImageProvider.h
    Migration.cpp Migration.h
    StudioProfiles.cpp StudioProfiles.h
    TaildropController.cpp TaildropController.h
    DealController.cpp DealController.h
    ClientModeController.cpp ClientModeController.h
    CameraDeck.cpp CameraDeck.h
    WifiCameraTracker.cpp WifiCameraTracker.h
    ProfileFile.cpp ProfileFile.h
    MosaicPlan.cpp MosaicPlan.h
    MosaicSettings.cpp MosaicSettings.h
    StationController.cpp StationControllerPeers.cpp StationController.h
    StudioSessionList.cpp StudioSessionList.h
    ShareController.cpp ShareController.h
    AppIcons.cpp AppIcons.h
    Channel.h)
target_include_directories(tetherstudio_ui PUBLIC ${CMAKE_SOURCE_DIR}/src)
# Pública: main.cpp y las pruebas ven el mismo canal (Channel.h).
target_compile_definitions(tetherstudio_ui PUBLIC TETHERSTUDIO_DEV=$<BOOL:${TETHERSTUDIO_DEV}>)
target_link_libraries(tetherstudio_ui PUBLIC tetherstudio_core Qt6::Quick Qt6::Concurrent)
tetherstudio_warnings(tetherstudio_ui)

# El QML va en una biblioteca estática con su plugin: lo usan la app y la
# prueba de carga (tst_qml_smoke).
qt_add_library(tetherstudio_qml STATIC)
# En la compilación cruzada (Windows desde la Mac), qmlcachegen es el de la Mac y
# su código no tiene por qué casar con el Qt de MSYS2 si cambia el último número de
# versión: el QML se compila al abrir la app (unos milisegundos al arrancar).
set(TETHERSTUDIO_QML_CACHEGEN)
if(CMAKE_CROSSCOMPILING)
    set(TETHERSTUDIO_QML_CACHEGEN NO_CACHEGEN)
endif()
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(tetherstudio_qml
    URI TetherStudio
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/TetherStudio
    ${TETHERSTUDIO_QML_CACHEGEN}
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/HomePage.qml
        qml/StudioSessionsPage.qml
        qml/CameraStrip.qml
        qml/CameraPanel.qml
        qml/UsbGuide.qml
        qml/CameraMenu.qml
        qml/AddCameraButton.qml
        qml/components/HouseMenu.qml
        qml/components/HouseMenuItem.qml
        qml/components/HouseMenuSeparator.qml
        qml/Mosaic.qml
        qml/MosaicTile.qml
        qml/MosaicWall.qml
        qml/GalleryPage.qml
        qml/ContactSheet.qml
        qml/GalleryShortcuts.qml
        qml/GalleryHeader.qml
        qml/GalleryNotices.qml
        qml/StorageAlert.qml
        qml/MissingAlert.qml
        qml/DeviceAlert.qml
        qml/GalleryBottomBar.qml
        qml/GalleryBulkBar.qml
        qml/PhotoCell.qml
        qml/InfoPanel.qml
        qml/ViewerPage.qml
        qml/ViewerStage.qml
        qml/ViewerTopBar.qml
        qml/ViewerActions.qml
        qml/ViewerStrip.qml
        qml/DealPill.qml
        qml/components/Glyph.qml
        qml/components/SizeSlider.qml
        qml/ExportSheet.qml
        qml/TaildropDevicePicker.qml
        qml/components/GoldButton.qml
        qml/components/FocusRing.qml
        qml/components/FocusFollow.qml
        qml/components/KeyTap.qml
        qml/components/Stars.qml
        qml/components/Toast.qml
        qml/CompareView.qml
        qml/DealSheet.qml
        qml/ProfileSwitcher.qml
        qml/PinPad.qml
        qml/SessionForm.qml
        qml/components/IconButton.qml
        qml/SettingsPage.qml
        qml/settings/SettingsCard.qml
        qml/settings/SwitchRow.qml
        qml/settings/NeedsProfile.qml
        qml/settings/AmountField.qml
        qml/settings/ProfileSettings.qml
        qml/settings/HomeSettings.qml
        qml/settings/SliderRow.qml
        qml/settings/TypesSettings.qml
        qml/settings/PackagesSettings.qml
        qml/settings/AdvancesSettings.qml
        qml/settings/GallerySettings.qml
        qml/settings/ClientSettings.qml
        qml/settings/CameraSettings.qml
        qml/settings/StationSettings.qml
        qml/settings/AdvancedSettings.qml
        qml/components/StatusDot.qml
        qml/components/HouseCombo.qml
        qml/components/PickBadge.qml
        qml/components/Segmented.qml
        qml/components/HouseField.qml
        qml/components/HouseSpinBox.qml
        qml/components/GoldSwitch.qml
        qml/components/ConfirmDialog.qml)

target_link_libraries(tetherstudio_qml PRIVATE Qt6::Quick)

qt_add_executable(tetherstudio main.cpp Bench.cpp Bench.h)
target_compile_definitions(tetherstudio PRIVATE TETHERSTUDIO_VERSION="${PROJECT_VERSION}")
target_link_libraries(tetherstudio PRIVATE tetherstudio_ui tetherstudio_qmlplugin Qt6::Quick Qt6::QuickControls2)
tetherstudio_warnings(tetherstudio)
set_target_properties(tetherstudio PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Windows: app de ventana, sin consola. Bench mide la memoria con psapi.
if(WIN32)
    set_target_properties(tetherstudio PROPERTIES WIN32_EXECUTABLE TRUE OUTPUT_NAME TetherStudio)
    target_link_libraries(tetherstudio PRIVATE psapi)
    # Icono y manifiesto (packaging/windows/tetherstudio.rc). El .ico lo dibuja
    # tetherstudio-icon; en la compilación cruzada no se puede ejecutar aquí, así que
    # cross-zip.sh lo genera en la Mac y lo pasa con TETHERSTUDIO_WIN_ICON_DIR.
    if(NOT TETHERSTUDIO_WIN_ICON_DIR)
        if(CMAKE_CROSSCOMPILING)
            message(FATAL_ERROR "Falta TETHERSTUDIO_WIN_ICON_DIR (carpeta con tetherstudio.ico)")
        endif()
        set(TETHERSTUDIO_WIN_ICON_DIR "${CMAKE_BINARY_DIR}/icon")
        add_custom_command(OUTPUT ${TETHERSTUDIO_WIN_ICON_DIR}/tetherstudio.ico
            COMMAND tetherstudio-icon ${TETHERSTUDIO_WIN_ICON_DIR}
            DEPENDS tetherstudio-icon COMMENT "Icono de la app")
    endif()
    set(TETHERSTUDIO_RC ${CMAKE_SOURCE_DIR}/packaging/windows/tetherstudio.rc)
    target_sources(tetherstudio PRIVATE ${TETHERSTUDIO_RC})
    set_source_files_properties(${TETHERSTUDIO_RC} PROPERTIES OBJECT_DEPENDS
        "${TETHERSTUDIO_WIN_ICON_DIR}/tetherstudio.ico;${CMAKE_SOURCE_DIR}/packaging/windows/tetherstudio.manifest")
    target_include_directories(tetherstudio PRIVATE ${TETHERSTUDIO_WIN_ICON_DIR}
        ${CMAKE_SOURCE_DIR}/packaging/windows)
endif()

# Paquete .app (packaging/macos/make-app.sh). En desarrollo sigue siendo un ejecutable suelto.
if(APPLE AND TETHERSTUDIO_BUNDLE)
    set(TETHERSTUDIO_ICNS "${CMAKE_BINARY_DIR}/icon/TetherStudio.icns")
    add_custom_command(OUTPUT ${TETHERSTUDIO_ICNS}
        COMMAND tetherstudio-icon ${CMAKE_BINARY_DIR}/icon
        COMMAND iconutil -c icns ${CMAKE_BINARY_DIR}/icon/TetherStudio.iconset -o ${TETHERSTUDIO_ICNS}
        DEPENDS tetherstudio-icon COMMENT "Icono de la app")
    target_sources(tetherstudio PRIVATE ${TETHERSTUDIO_ICNS})
    set_source_files_properties(${TETHERSTUDIO_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    configure_file(${CMAKE_SOURCE_DIR}/packaging/macos/Info.plist.in ${CMAKE_BINARY_DIR}/Info.plist @ONLY)
    set_target_properties(tetherstudio PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME ReveluzCapture
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_BINARY_DIR}/Info.plist)
endif()

# Tipografías libres (SIL OFL) si están en assets/fonts; si no, las del sistema.
file(GLOB TETHERSTUDIO_FONTS ${CMAKE_SOURCE_DIR}/assets/fonts/*.ttf ${CMAKE_SOURCE_DIR}/assets/fonts/*.otf)
if(TETHERSTUDIO_FONTS)
    qt_add_resources(tetherstudio "fonts" PREFIX "/fonts" BASE ${CMAKE_SOURCE_DIR}/assets/fonts
        FILES ${TETHERSTUDIO_FONTS})
endif()

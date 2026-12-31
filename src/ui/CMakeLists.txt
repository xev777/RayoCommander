set(RC_UI_SOURCES
    app_main.cpp
    MainWindow.cpp
    PanelTableModel.cpp
    PanelTableView.cpp
    PanelViewLogic.cpp
    PanelBriefView.cpp
    PanelItemDelegate.cpp
    FunctionKeyBar.cpp
    CommandLineWidget.cpp
    TransferQueueDialog.cpp
    OptionsDialog.cpp
    UserMenuDialog.cpp
    UserMenuEditorDialog.cpp
    NcdDialog.cpp
    BookmarksDialog.cpp
    ViewerDialog.cpp
    EditorDialog.cpp
    SearchDialog.cpp
    MultiRenameDialog.cpp
    PropertiesDialog.cpp
    HelpContent.cpp
    ShortcutsDialog.cpp
    DuplicatesDialog.cpp
    EmptyFoldersDialog.cpp
    ToolbarButtonsDialog.cpp
    IconFactory.cpp
    PanelHeaderView.cpp
    HelpDialog.cpp
    DriveBar.cpp
    ZipOperations.cpp
    TreemapWidget.cpp
    DiskUsageDialog.cpp
    SplashWindow.cpp
    CodeEditor.cpp
    SyntaxHighlighter.cpp
    CommandPaletteDialog.cpp
    QuickViewWidget.cpp
    ConflictDialog.cpp
    VolumeMonitor.cpp
    RemoteCopyDialog.cpp
    ShareService.cpp
    SendToDeviceDialog.cpp
    SyncDirsDialog.cpp
    TerminalPanel.cpp
    theme/Theme.h
    theme/ThemeManager.cpp
    theme/ClassicTheme.cpp
    theme/ModernThemes.cpp
)

if(WIN32)
    list(APPEND RC_UI_SOURCES
        ${CMAKE_SOURCE_DIR}/assets/app_icon.rc
        ${CMAKE_SOURCE_DIR}/assets/RayoCommander.manifest
    )
endif()

qt_add_executable(rayocommander_app ${RC_UI_SOURCES})

# Without this, MSVC links a console-subsystem exe: a black cmd-style window shows up
# behind the actual (GUI) window on every launch, because qt_add_executable() does not
# reliably infer WIN32_EXECUTABLE on its own. Harmless no-op on Linux/macOS.
set_target_properties(rayocommander_app PROPERTIES WIN32_EXECUTABLE TRUE)

target_include_directories(rayocommander_app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rayocommander_app PRIVATE
    rc_core
    rc_filesystem
    rc_input
    rc_operations
    rc_i18n
    rc_settings
    rc_share
    Qt6::Widgets
    # QZipReader/QZipWriter (ZipOperations.cpp) are QtGui *private* API: undocumented,
    # no ABI/API stability guarantee across Qt versions -- accepted deliberately to avoid
    # a new third-party archive library dependency just for ZIP compress/extract.
    Qt6::GuiPrivate
)

# Spanish is the tr() source text itself (see TranslationManager) -- only English needs
# a compiled catalog. rayocommander_en.ts is the one file to keep 0% "unfinished" in.
qt_add_translations(rayocommander_app
    TS_FILES ${CMAKE_SOURCE_DIR}/translations/rayocommander_en.ts
    RESOURCE_PREFIX "/translations"
)

# Qt's own Spanish texts (OK/Cancel/Yes/No... of the standard dialogs), from Qt's translations (LGPL).
qt_add_resources(rayocommander_app "qt_spanish"
    PREFIX "/translations"
    BASE ${CMAKE_SOURCE_DIR}/translations
    FILES ${CMAKE_SOURCE_DIR}/translations/qtbase_es.qm
)

# Classic theme's DOS-style font (CC BY-SA 4.0, see themes/classic/fonts/ATTRIBUTION.md).
qt_add_resources(rayocommander_app "classic_theme_fonts"
    PREFIX "/fonts"
    BASE ${CMAKE_SOURCE_DIR}/themes/classic/fonts
    FILES ${CMAKE_SOURCE_DIR}/themes/classic/fonts/Px437_IBM_VGA_8x16.ttf
)

# App/window icon (original artwork, see assets/app_icon.rc for the .exe icon). The
# resource carries the .png, not the .ico: PNG decoding is built into Qt Gui itself,
# while .ico decoding goes through the imageformats/qico(d) plugin, which isn't
# guaranteed to be present for a Debug Qt kit -- avoids a silent null-pixmap failure in
# every in-app use of the icon (About tab, splash) that isn't the taskbar/window icon.
set_source_files_properties(${CMAKE_SOURCE_DIR}/assets/RayoCommander.png
    PROPERTIES QT_RESOURCE_ALIAS "app.png"
)
qt_add_resources(rayocommander_app "app_icon"
    PREFIX "/icons"
    BASE ${CMAKE_SOURCE_DIR}/assets
    FILES ${CMAKE_SOURCE_DIR}/assets/RayoCommander.png
)

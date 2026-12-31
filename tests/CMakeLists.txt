include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.7.1
)
FetchContent_MakeAvailable(Catch2)

add_executable(rc_tests
    input/KeyDispatcherTest.cpp
    filesystem/DirectoryListingTest.cpp
    filesystem/PathUtilsTest.cpp
    filesystem/DiskUsageScannerTest.cpp
    filesystem/DuplicateFinderTest.cpp
    filesystem/AudioTagsTest.cpp
    filesystem/EmptyFoldersAndVerifyTest.cpp
    filesystem/NameTransformsTest.cpp
    filesystem/FileSearchEngineTest.cpp
    filesystem/DirectoryScannerTest.cpp
    filesystem/DirectorySyncTest.cpp
    filesystem/FileIndexTest.cpp
    filesystem/ErrorMessagesTest.cpp
    filesystem/PathSafetyTest.cpp
    operations/CopyJobTest.cpp
    operations/RateLimiterTest.cpp
    operations/ConflictScanTest.cpp
    operations/RemoteCommandTest.cpp
    operations/UpdateCheckTest.cpp
    operations/ArchiveCreateTest.cpp
    share/ShareTest.cpp
    input/KeyRemapTest.cpp
    ui/ShortcutsDialogTest.cpp
    ui/NameFilterTest.cpp
    ui/IconFactoryTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/IconFactory.cpp
    ui/DuplicatesDialogTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/DuplicatesDialog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/ShortcutsDialog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/HelpDialog.cpp
    operations/UndoManagerTest.cpp
    settings/AppSettingsTest.cpp
    ui/ZipOperationsTest.cpp
    ui/ImageFormatsTest.cpp
    ui/SelectionTest.cpp
    ui/HelpContentTest.cpp
    ui/TranslationCatalogTest.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/HelpContent.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/PanelTableView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/PanelHeaderView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/PanelViewLogic.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/PanelBriefView.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/PanelTableModel.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/ui/ZipOperations.cpp
)
target_include_directories(rc_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
target_compile_definitions(rc_tests PRIVATE RC_TRANSLATIONS_DIR="${CMAKE_SOURCE_DIR}/translations" RC_BUILD_QM_DIR="${CMAKE_BINARY_DIR}/src/ui")
target_link_libraries(rc_tests PRIVATE
    rc_core
    rc_filesystem
    rc_input
    rc_operations
    rc_settings
    rc_share
    Qt6::Core
    Qt6::Network
    Qt6::Gui
    Qt6::GuiPrivate
    Qt6::Widgets
    Qt6::Test
    Catch2::Catch2WithMain
)

include(CTest)
include(Catch)
catch_discover_tests(rc_tests)

add_library(rc_filesystem STATIC
    DirectoryListing.cpp
    PathUtils.cpp
    DiskUsageScanner.cpp
    FileSearchEngine.cpp
    DirectoryScanner.cpp
    DirectorySync.cpp
    RecycleBin.cpp
    FileIndex.cpp
    ErrorMessages.cpp
    PathSafety.cpp
    DuplicateFinder.cpp
    AudioTags.cpp
    EmptyFolders.cpp
    NameTransforms.cpp
)
target_include_directories(rc_filesystem PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_filesystem PUBLIC rc_core Qt6::Core)

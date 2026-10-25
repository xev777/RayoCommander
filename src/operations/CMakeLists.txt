add_library(rc_operations STATIC
    CopyJob.cpp
    ConflictScan.cpp
    RemoteCommand.cpp
)
target_include_directories(rc_operations PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_operations PUBLIC rc_core rc_filesystem Qt6::Core)

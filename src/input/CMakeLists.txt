add_library(rc_input STATIC
    KeymapTable.cpp
    KeyDispatcher.cpp
)
target_include_directories(rc_input PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_input PUBLIC rc_core Qt6::Core Qt6::Gui)

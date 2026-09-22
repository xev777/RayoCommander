add_library(rc_core INTERFACE)
target_include_directories(rc_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_core INTERFACE Qt6::Core)

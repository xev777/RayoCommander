add_library(rc_settings STATIC
    AppSettings.cpp
)
target_include_directories(rc_settings PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_settings PUBLIC rc_core Qt6::Core)

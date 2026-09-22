add_library(rc_i18n STATIC
    TranslationManager.cpp
)
target_include_directories(rc_i18n PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_i18n PUBLIC rc_core Qt6::Core)

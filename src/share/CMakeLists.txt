add_library(rc_share STATIC
    ShareCrypto.cpp
    ShareChannel.cpp
    ShareStore.cpp
    ShareTransfer.cpp
    ShareReceiver.cpp
    ShareSender.cpp
    ShareDiscovery.cpp
)
target_include_directories(rc_share PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(rc_share PUBLIC rc_core rc_filesystem Qt6::Core Qt6::Network)

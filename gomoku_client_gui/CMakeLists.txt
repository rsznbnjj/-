# Always find Qt5 and OpenSSL — targets are needed by the executable below
cmake_minimum_required(VERSION 3.14)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt5 REQUIRED COMPONENTS Core Network Widgets Concurrent)
find_package(OpenSSL REQUIRED)

get_filename_component(PROJECT_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)

# Skip library targets when built as part of root project (they already exist)
if(NOT TARGET gomoku_client_network)
    project(gomoku-client-app LANGUAGES CXX)
    set(NETWORK_SRC_DIR ${PROJECT_ROOT}/client/src/network)
    add_library(gomoku_client_network STATIC
        ${NETWORK_SRC_DIR}/ProtocolCodec.cpp
        ${NETWORK_SRC_DIR}/ProtocolCodec.h
        ${NETWORK_SRC_DIR}/NetworkManager.cpp
        ${NETWORK_SRC_DIR}/NetworkManager.h
    )
    target_include_directories(gomoku_client_network PUBLIC ${PROJECT_ROOT}/client/src)
    target_link_libraries(gomoku_client_network PUBLIC Qt5::Core Qt5::Network ws2_32)
endif()

if(NOT TARGET gomoku_client_crypto)
    set(CRYPTO_SRC_DIR ${PROJECT_ROOT}/client/src/crypto)
    add_library(gomoku_client_crypto STATIC
        ${CRYPTO_SRC_DIR}/CryptoSession.cpp
        ${CRYPTO_SRC_DIR}/CryptoSession.h
        ${CRYPTO_SRC_DIR}/SessionCipher.cpp
        ${CRYPTO_SRC_DIR}/SessionCipher.h
        ${CRYPTO_SRC_DIR}/HandshakeCrypto.cpp
        ${CRYPTO_SRC_DIR}/HandshakeCrypto.h
    )
    target_include_directories(gomoku_client_crypto PUBLIC ${PROJECT_ROOT}/client/src)
    target_link_libraries(gomoku_client_crypto PUBLIC OpenSSL::Crypto gomoku_client_network)
endif()

add_executable(gomoku_client WIN32
    main.cpp
    LoginWidget.h
    LoginWidget.cpp
    RegisterWidget.h
    RegisterWidget.cpp
    ForgotPwdWidget.h
    ForgotPwdWidget.cpp
    GameMainWindow.h
    GameMainWindow.cpp
    ChangePasswordDialog.h
    ChangePasswordDialog.cpp
    LobbyWidget.h
    LobbyWidget.cpp
    CreateRoomDialog.h
    CreateRoomDialog.cpp
    RankItemDelegate.h
    RankItemDelegate.cpp
    AiDuelWidget.h
    AiDuelWidget.cpp
    RoomWidget.h
    RoomWidget.cpp
)

target_include_directories(gomoku_client PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(gomoku_client PRIVATE ${PROJECT_ROOT}/client/src)

target_compile_options(gomoku_client PRIVATE /utf-8)

target_link_libraries(gomoku_client
    gomoku_client_network
    gomoku_client_crypto
    Qt5::Core Qt5::Network Qt5::Widgets Qt5::Concurrent ws2_32 dwmapi
)

cmake_minimum_required(VERSION 3.14)
project(gomoku-client LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# --- Shared proto definitions ---
set(GOMOKU_PROTO_DIR "${CMAKE_SOURCE_DIR}/proto")

find_package(Qt5 REQUIRED COMPONENTS Core Network Test)

# --- OpenSSL ---
set(OPENSSL_ROOT_DIR "D:/OpenSSL-Win64")
find_package(OpenSSL REQUIRED)

# --- Network library ---
add_library(gomoku_client_network
    src/network/ProtocolCodec.cpp
    src/network/ProtocolCodec.h
    src/network/NetworkManager.cpp
    src/network/NetworkManager.h
)
target_include_directories(gomoku_client_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${GOMOKU_PROTO_DIR})
target_link_libraries(gomoku_client_network PUBLIC Qt5::Core Qt5::Network ws2_32)

# --- Crypto library ---
add_library(gomoku_client_crypto
    src/crypto/CryptoSession.cpp
    src/crypto/CryptoSession.h
    src/crypto/SessionCipher.cpp
    src/crypto/SessionCipher.h
    src/crypto/HandshakeCrypto.cpp
    src/crypto/HandshakeCrypto.h
)
target_include_directories(gomoku_client_crypto PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${GOMOKU_PROTO_DIR})
target_link_libraries(gomoku_client_crypto PUBLIC OpenSSL::Crypto)
target_link_libraries(gomoku_client_crypto PRIVATE gomoku_client_network)

# --- Tests ---
add_executable(test_protocol_codec
    tests/test_protocol_codec.cpp
)
target_link_libraries(test_protocol_codec
    gomoku_client_network
    Qt5::Core Qt5::Test
)
target_include_directories(test_protocol_codec PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_network_manager
    tests/test_network_manager.cpp
)
target_link_libraries(test_network_manager
    gomoku_client_network
    gomoku_client_crypto
    Qt5::Core Qt5::Network Qt5::Test
)
target_include_directories(test_network_manager PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_crypto
    tests/test_crypto.cpp
)
target_link_libraries(test_crypto
    gomoku_client_crypto
    Qt5::Core Qt5::Test
)
target_include_directories(test_crypto PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_handshake_protocol
    tests/test_handshake_protocol.cpp
)
target_link_libraries(test_handshake_protocol
    gomoku_client_crypto
    ws2_32
)
target_include_directories(test_handshake_protocol PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_nm_live
    tests/test_nm_live.cpp
)
target_link_libraries(test_nm_live
    gomoku_client_network
    gomoku_client_crypto
    Qt5::Core Qt5::Network
)
target_include_directories(test_nm_live PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_account_e2e
    tests/test_account_e2e.cpp
)
target_link_libraries(test_account_e2e
    gomoku_client_network
    gomoku_client_crypto
    Qt5::Core Qt5::Network
)
target_include_directories(test_account_e2e PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(test_login_only
    tests/test_login_only.cpp
)
target_link_libraries(test_login_only
    gomoku_client_network
    gomoku_client_crypto
    Qt5::Core Qt5::Network
)
target_include_directories(test_login_only PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

enable_testing()
add_test(NAME test_protocol_codec  COMMAND test_protocol_codec)
add_test(NAME test_network_manager COMMAND test_network_manager)
add_test(NAME test_crypto          COMMAND test_crypto)




cmake_minimum_required(VERSION 3.14)
project(gomoku-client LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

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
target_include_directories(gomoku_client_network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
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
target_include_directories(gomoku_client_crypto PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(gomoku_client_crypto PUBLIC OpenSSL::Crypto gomoku_client_network)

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

enable_testing()
add_test(NAME test_protocol_codec  COMMAND test_protocol_codec)
add_test(NAME test_network_manager COMMAND test_network_manager)
add_test(NAME test_crypto          COMMAND test_crypto)

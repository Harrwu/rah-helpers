cmake_minimum_required(VERSION 3.20)
project(rah VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
option(RAH_BUILD_TESTS "Build rah tests" ON)

find_package(OpenSSL REQUIRED)

add_library(rah_json src/json.cpp)
target_compile_features(rah_json PUBLIC cxx_std_20)
target_include_directories(rah_json PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(rah_json PRIVATE OpenSSL::Crypto)
set_target_properties(rah_json PROPERTIES EXPORT_NAME json POSITION_INDEPENDENT_CODE ON)

add_library(rah_net src/tcp_socket.cpp src/tls_socket.cpp)
target_compile_features(rah_net PUBLIC cxx_std_20)
target_include_directories(rah_net PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include/rah/net> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/rah/net>)
target_link_libraries(rah_net PRIVATE OpenSSL::SSL OpenSSL::Crypto)
set_target_properties(rah_net PROPERTIES EXPORT_NAME net POSITION_INDEPENDENT_CODE ON)

add_library(rah_all INTERFACE)
target_link_libraries(rah_all INTERFACE rah_net rah_json)
set_target_properties(rah_all PROPERTIES EXPORT_NAME rah)

add_library(rah::json ALIAS rah_json)
add_library(rah::net ALIAS rah_net)
add_library(rah::rah ALIAS rah_all)

install(TARGETS rah_net rah_json rah_all EXPORT rahTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/rah DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT rahTargets NAMESPACE rah:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/rah)

configure_package_config_file(cmake/rahConfig.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/rahConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/rah)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/rahConfigVersion.cmake COMPATIBILITY SameMajorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/rahConfig.cmake ${CMAKE_CURRENT_BINARY_DIR}/rahConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/rah)

foreach(pc rah rah-net rah-json)
    configure_file(cmake/${pc}.pc.in ${CMAKE_CURRENT_BINARY_DIR}/${pc}.pc @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${pc}.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endforeach()

if(RAH_BUILD_TESTS)
    enable_testing()
    add_executable(test_json tests/test_json.cpp)
    target_link_libraries(test_json PRIVATE rah::json)
    add_test(NAME test_json COMMAND test_json)
    add_executable(example_https examples/https_get.cpp)
    target_link_libraries(example_https PRIVATE rah::rah)
endif()

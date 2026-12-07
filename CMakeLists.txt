# Copyright 2026 - Cambrionix Ltd
#
# Licensed under the Apache License 2.0 (the "License").  You may not use
# this file except in compliance with the License.  You can obtain a copy
# in the file LICENSE in the source distribution or at
# https://www.openssl.org/source/license.html
#
# Native CMake build of static libcrypto and libssl. The source lists and the
# platform independent generated files are produced by
# cmake/update-generated.pl; the platform dependent headers are written to
# the binary directory at configure time.

cmake_minimum_required(VERSION 3.20)

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/VERSION.dat" _openssl_version_dat)
foreach(_line IN LISTS _openssl_version_dat)
    if(_line MATCHES "^(MAJOR|MINOR|PATCH)=([0-9]+)$")
        set(_openssl_version_${CMAKE_MATCH_1} ${CMAKE_MATCH_2})
    endif()

endforeach()

project(openssl
    VERSION ${_openssl_version_MAJOR}.${_openssl_version_MINOR}.${_openssl_version_PATCH}
    LANGUAGES C)

if(PROJECT_IS_TOP_LEVEL AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(cmake/OpenSSLSources.cmake)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(_openssl_default_dir "C:/Program Files/Cambrionix/OpenSSL")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(_openssl_default_dir "/private/etc/ssl")
else()
    set(_openssl_default_dir "/etc/ssl")
endif()

set(OPENSSL_OPENSSLDIR "${_openssl_default_dir}" CACHE STRING
    "Directory compiled into libcrypto for openssl.cnf, certs and cert.pem")
set(OPENSSL_MODULESDIR "${OPENSSL_OPENSSLDIR}/ossl-modules" CACHE STRING
    "Directory compiled into libcrypto for provider modules")
option(OPENSSL_BUILD_TESTS "Build the OpenSSL CMake smoke tests" ${PROJECT_IS_TOP_LEVEL})

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(OPENSSL_DSO_EXTENSION ".dll")
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(_openssl_sys "WIN64A")
    else()
        set(_openssl_sys "WIN32")
    endif()

elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(OPENSSL_DSO_EXTENSION ".dylib")
    set(_openssl_sys "MACOSX")
else()
    set(OPENSSL_DSO_EXTENSION ".so")
    set(_openssl_sys "")
endif()

if(_openssl_sys)
    set(OPENSSL_SYS_DEFINES "# ifndef OPENSSL_SYS_${_openssl_sys}\n#  define OPENSSL_SYS_${_openssl_sys} 1\n# endif\n")
else()
    set(OPENSSL_SYS_DEFINES "")
endif()

set(OPENSSL_RC4_INT "unsigned int")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|aarch64)")
    set(OPENSSL_RC4_INT "unsigned char")
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        set(SIXTY_FOUR_BIT ON)
    else()
        set(SIXTY_FOUR_BIT_LONG ON)
    endif()

else()
    set(THIRTY_TWO_BIT ON)
    set(BN_LLONG ON)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(OPENSSL_PLATFORM "VC-${_openssl_sys}")
else()
    set(OPENSSL_PLATFORM "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")
endif()

set(_openssl_gen "${PROJECT_BINARY_DIR}/openssl-generated")
configure_file(cmake/configuration.h.cmake "${_openssl_gen}/include/openssl/configuration.h" @ONLY)
configure_file(cmake/bn_conf.h.cmake "${_openssl_gen}/include/crypto/bn_conf.h" @ONLY)
configure_file(cmake/dso_conf.h.cmake "${_openssl_gen}/include/crypto/dso_conf.h" @ONLY)
configure_file(cmake/buildinf.h.cmake "${_openssl_gen}/crypto/buildinf.h" @ONLY)

set(OPENSSL_GENERATED_INCLUDE_DIR "${_openssl_gen}/include" CACHE INTERNAL "")

function(_openssl_dirs out)
    set(dirs)
    foreach(dir IN LISTS ARGN)
        list(APPEND dirs "${_openssl_gen}/${dir}" "${PROJECT_SOURCE_DIR}/${dir}")
    endforeach()

    set(${out} ${dirs} PARENT_SCOPE)
endfunction()

function(_openssl_source_includes group_includes)
    set(sources ${ARGN})
    foreach(src IN LISTS sources)
        set(extra)
        foreach(entry IN LISTS OPENSSL_SOURCE_INCLUDES)
            if(entry MATCHES "^([^=]+)=(.*)$" AND CMAKE_MATCH_1 STREQUAL src)
                string(REPLACE "," ";" extra "${CMAKE_MATCH_2}")
            endif()

        endforeach()

        _openssl_dirs(dirs ${extra} ${${group_includes}})
        if(dirs)
            set_source_files_properties("${PROJECT_SOURCE_DIR}/${src}" PROPERTIES INCLUDE_DIRECTORIES "${dirs}")
        endif()

    endforeach()

endfunction()

set(_openssl_no_includes)
_openssl_source_includes(_openssl_no_includes ${OPENSSL_CRYPTO_SOURCES})
_openssl_source_includes(OPENSSL_PROVIDER_COMMON_INCLUDES ${OPENSSL_PROVIDER_COMMON_SOURCES})
_openssl_source_includes(OPENSSL_PROVIDER_DEFAULT_INCLUDES ${OPENSSL_PROVIDER_DEFAULT_SOURCES})
_openssl_source_includes(OPENSSL_PROVIDER_LEGACY_INCLUDES ${OPENSSL_PROVIDER_LEGACY_SOURCES})
_openssl_source_includes(_openssl_no_includes ${OPENSSL_SSL_SOURCES})

list(TRANSFORM OPENSSL_CRYPTO_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")
list(TRANSFORM OPENSSL_PROVIDER_COMMON_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")
list(TRANSFORM OPENSSL_PROVIDER_DEFAULT_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")
list(TRANSFORM OPENSSL_PROVIDER_LEGACY_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")
list(TRANSFORM OPENSSL_SSL_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")

set(_openssl_private_defines
    OPENSSL_BUILDING_OPENSSL
    OPENSSL_PIC
    "OPENSSLDIR=\"${OPENSSL_OPENSSLDIR}\""
    "ENGINESDIR=\"${OPENSSL_OPENSSLDIR}/engines-${PROJECT_VERSION_MAJOR}\""
    "MODULESDIR=\"${OPENSSL_MODULESDIR}\"")

include(TestBigEndian)
test_big_endian(_openssl_big_endian)
if(_openssl_big_endian)
    list(APPEND _openssl_private_defines B_ENDIAN)
else()
    list(APPEND _openssl_private_defines L_ENDIAN)
endif()

set(_openssl_public_defines)
set(_openssl_link_libraries)
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    list(APPEND _openssl_private_defines
        OPENSSL_SYS_WIN32 WIN32_LEAN_AND_MEAN UNICODE _UNICODE
        _CRT_SECURE_NO_DEPRECATE _WINSOCK_DEPRECATED_NO_WARNINGS)
    list(APPEND _openssl_link_libraries ws2_32 gdi32 advapi32 crypt32 user32)
else()
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
    list(APPEND _openssl_link_libraries Threads::Threads)
    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        list(APPEND _openssl_private_defines _REENTRANT)
    else()
        list(APPEND _openssl_private_defines OPENSSL_USE_NODELETE)
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            list(APPEND _openssl_link_libraries atomic)
        endif()

    endif()

endif()

_openssl_dirs(_openssl_public_includes include)
_openssl_dirs(_openssl_crypto_includes ${OPENSSL_CRYPTO_INCLUDES})
_openssl_dirs(_openssl_ssl_includes ${OPENSSL_SSL_INCLUDES})

add_library(crypto STATIC
    ${OPENSSL_CRYPTO_SOURCES}
    ${OPENSSL_PROVIDER_COMMON_SOURCES}
    ${OPENSSL_PROVIDER_DEFAULT_SOURCES}
    ${OPENSSL_PROVIDER_LEGACY_SOURCES})
target_include_directories(crypto
    PUBLIC "$<BUILD_INTERFACE:${_openssl_public_includes}>"
    PRIVATE ${_openssl_crypto_includes})
target_compile_definitions(crypto PRIVATE ${_openssl_private_defines} ${OPENSSL_CRYPTO_DEFINES})
target_link_libraries(crypto PUBLIC ${_openssl_link_libraries})

add_library(ssl STATIC ${OPENSSL_SSL_SOURCES})
target_include_directories(ssl PRIVATE ${_openssl_ssl_includes})
target_compile_definitions(ssl PRIVATE ${_openssl_private_defines} ${OPENSSL_SSL_DEFINES})
target_link_libraries(ssl PUBLIC crypto)

foreach(_target crypto ssl)
    set_target_properties(${_target} PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS ON
        POSITION_INDEPENDENT_CODE ON)
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        set_target_properties(${_target} PROPERTIES OUTPUT_NAME "lib${_target}")
    endif()

    target_compile_options(${_target} PRIVATE
        $<$<C_COMPILER_ID:MSVC>:/wd4090 /wd4133 /wd4244 /wd4267 /wd4319 /wd4334>
        $<$<C_COMPILER_ID:AppleClang,Clang>:-Wno-shorten-64-to-32>)
endforeach()

if(CMAKE_GENERATOR STREQUAL "Xcode")
    set_target_properties(crypto ssl PROPERTIES STATIC_LIBRARY_OPTIONS "-no_warning_for_no_symbols")
endif()

add_library(OpenSSL::Crypto ALIAS crypto)
add_library(OpenSSL::SSL ALIAS ssl)

if(OPENSSL_BUILD_TESTS)
    enable_testing()
    add_executable(openssl_cmake_tls_test cmake/test/tls_handshake.c)
    target_link_libraries(openssl_cmake_tls_test PRIVATE OpenSSL::SSL)
    add_test(NAME openssl_cmake_tls_test COMMAND openssl_cmake_tls_test)
endif()

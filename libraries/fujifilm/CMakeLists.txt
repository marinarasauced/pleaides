cmake_minimum_required(VERSION 3.20)
project(fujifilm VERSION 1.34.10 LANGUAGES CXX)

include(GNUInstallDirs)

set(FUJIFILM_ARCH "${CMAKE_SYSTEM_PROCESSOR}" CACHE STRING "Target SDK architecture (aarch64)")

if(FUJIFILM_ARCH STREQUAL "aarch64" OR FUJIFILM_ARCH STREQUAL "arm64")
    set(FUJIFILM_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/lib/aarch64")
else()
    message(FATAL_ERROR
        "Unsupported FUJIFILM_ARCH='${FUJIFILM_ARCH}': "
        "only aarch64 binaries are staged under vendor/lib/.")
endif()

add_library(fujifilm INTERFACE)
add_library(fujifilm::fujifilm ALIAS fujifilm)

target_include_directories(fujifilm
    INTERFACE
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(fujifilm
    INTERFACE
        ${CMAKE_DL_LIBS}
)

set(FUJIFILM_VENDOR_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/headers")
set(FUJIFILM_HEADER_DEST "${CMAKE_INSTALL_INCLUDEDIR}/fujifilm")

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/xt5.hpp"
    DESTINATION "${FUJIFILM_HEADER_DEST}"
)

install(FILES
    "${FUJIFILM_VENDOR_INCLUDE_DIR}/XAPI.h"
    "${FUJIFILM_VENDOR_INCLUDE_DIR}/XAPIOpt.h"
    "${FUJIFILM_VENDOR_INCLUDE_DIR}/X-T5.h"
    "${FUJIFILM_VENDOR_INCLUDE_DIR}/XAPI_MOV.h"
    "${FUJIFILM_VENDOR_INCLUDE_DIR}/XAPIOpt_MOV.h"
    "${FUJIFILM_VENDOR_INCLUDE_DIR}/X-T5_MOV.h"
    DESTINATION "${FUJIFILM_HEADER_DEST}/vendor"
)

install(PROGRAMS
    "${FUJIFILM_LIB_DIR}/XAPI.so"
    "${FUJIFILM_LIB_DIR}/FF0016API.so"
    "${FUJIFILM_LIB_DIR}/FTLPTP.so"
    "${FUJIFILM_LIB_DIR}/FTLPTPIP.so"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)

set(FUJIFILM_DATADIR "${CMAKE_INSTALL_DATADIR}/fujifilm")

install(FILES "${FUJIFILM_LIB_DIR}/XSDK.DAT"
    DESTINATION "${FUJIFILM_DATADIR}"
)
install(FILES "${FUJIFILM_LIB_DIR}/XSDK.DAT"
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

install(TARGETS fujifilm
    EXPORT fujifilmTargets
)

install(EXPORT fujifilmTargets
    FILE fujifilmConfig.cmake
    NAMESPACE fujifilm::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/fujifilm"
)

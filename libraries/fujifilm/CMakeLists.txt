cmake_minimum_required(VERSION 3.20)
project(fujifilm VERSION 1.34.10 LANGUAGES CXX)

include(GNUInstallDirs)

set(FUJIFILM_ARCH "${CMAKE_SYSTEM_PROCESSOR}" CACHE STRING "Target SDK architecture (aarch64)")

if(FUJIFILM_ARCH STREQUAL "aarch64" OR FUJIFILM_ARCH STREQUAL "arm64")
    set(FUJIFILM_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/so/aarch64")
else()
    message(FATAL_ERROR
        "Unsupported FUJIFILM_ARCH='${FUJIFILM_ARCH}' : "
        "only aarch64 binaries are staged under vendor/so/.")
endif()

set(FUJIFILM_VENDOR_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/h")
set(FUJIFILM_HEADER_DEST "${CMAKE_INSTALL_INCLUDEDIR}/fujifilm")

add_library(fujifilm STATIC
    src/api.cpp
    src/sdk.cpp
    src/image.cpp
    src/units.cpp
    src/camera.cpp
    src/camera/capture.cpp
    src/camera/exposure.cpp
    src/camera/focus.cpp
)
add_library(fujifilm::fujifilm ALIAS fujifilm)

set_target_properties(fujifilm PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)
target_compile_features(fujifilm PUBLIC cxx_std_20)
target_include_directories(fujifilm
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${FUJIFILM_VENDOR_INCLUDE_DIR}
)
target_link_libraries(fujifilm
    PRIVATE
        ${CMAKE_DL_LIBS}
)

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/camera.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/error.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/fujifilm.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/image.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/sdk.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/units.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/xt5.hpp"
    DESTINATION "${FUJIFILM_HEADER_DEST}"
)

install(FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/camera/capture.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/camera/exposure.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/camera/focus.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/camera/preset.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/fujifilm/camera/properties.hpp"
    DESTINATION "${FUJIFILM_HEADER_DEST}/camera"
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

# XSDK looks for XSDK.DAT alongside the executable at runtime; install into both DATADIR and BINDIR.
install(FILES "${FUJIFILM_LIB_DIR}/XSDK.DAT"
    DESTINATION "${FUJIFILM_DATADIR}"
)
install(FILES "${FUJIFILM_LIB_DIR}/XSDK.DAT"
    DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

install(TARGETS fujifilm
    EXPORT fujifilmTargets
)

option(FUJIFILM_PYTHON "Build the fujifilm Python module if pybind11 is found" ON)
if(FUJIFILM_PYTHON)
    find_package(Python3 COMPONENTS Interpreter Development.Module)
    find_package(pybind11 CONFIG QUIET)
    if(Python3_FOUND AND pybind11_FOUND)
        pybind11_add_module(fujifilm_python MODULE py/module.cpp)
        set_target_properties(fujifilm_python PROPERTIES OUTPUT_NAME fujifilm)
        target_compile_features(fujifilm_python PRIVATE cxx_std_20)
        target_include_directories(fujifilm_python PRIVATE ${FUJIFILM_VENDOR_INCLUDE_DIR})
        target_link_libraries(fujifilm_python PRIVATE fujifilm::fujifilm)
        install(TARGETS fujifilm_python
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}/python3"
        )
    else()
        message(STATUS "fujifilm : Python module skipped (needs python3-dev and pybind11-dev)")
    endif()
endif()

install(EXPORT fujifilmTargets
    FILE fujifilmConfig.cmake
    NAMESPACE fujifilm::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/fujifilm"
)

cmake_minimum_required(VERSION 3.20)
project(fujicli VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)

find_package(fujifilm REQUIRED)

add_executable(fuji
    src/main.cpp
    src/cli.cpp
    src/output.cpp
    src/commands/general.cpp
    src/commands/camera.cpp
    src/commands/capture.cpp
    src/commands/exposure.cpp
    src/commands/focus.cpp
)

target_compile_features(fuji PRIVATE cxx_std_20)
target_include_directories(fuji
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_link_libraries(fuji
    PRIVATE
        fujifilm::fujifilm
)

install(TARGETS fuji
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)

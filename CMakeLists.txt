cmake_minimum_required(VERSION 3.16)

# Each build directory keeps its own sdkconfig, generated from
# sdkconfig.defaults (plus overlays such as sdkconfig.test).
set(SDKCONFIG "${CMAKE_BINARY_DIR}/sdkconfig")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(COMPONENTS main)
project(esp-amy-synth)

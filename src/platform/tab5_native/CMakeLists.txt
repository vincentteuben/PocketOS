cmake_minimum_required(VERSION 3.16)
set(IDF_TARGET esp32p4 CACHE STRING "Native Tab5 target")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(pocketos_tab5_native)

# ghost-beam: one ESP-IDF project, two roles. Build through tools/idf.ps1 (or pass -D GB_ROLE=...).
cmake_minimum_required(VERSION 3.16)

set(GB_ROLE "" CACHE STRING "Board role: node-a (beacon sender) or node-b (CSI sensor)")
if(NOT GB_ROLE MATCHES "^node-(a|b)$")
    message(FATAL_ERROR "Set GB_ROLE to node-a or node-b (got '${GB_ROLE}')")
endif()

set(SDKCONFIG_DEFAULTS "sdkconfig.defaults;sdkconfig.defaults.${GB_ROLE}")
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.local")
    list(APPEND SDKCONFIG_DEFAULTS "sdkconfig.defaults.local")
endif()
# Home install build (tools/idf.ps1 -Deploy): last, so it wins over everything above.
option(GB_DEPLOY "Build for a home install: no console test commands" OFF)
if(GB_DEPLOY)
    list(APPEND SDKCONFIG_DEFAULTS "sdkconfig.defaults.deploy")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(ghost-beam)

# Builds one example of programs/examples as a program the esp32 port loads with exec:
#   idf.py -B build/<example> -DPDI_PROGRAM=<example> set-target esp32 elf
cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED PDI_PROGRAM)
    set(PDI_PROGRAM hello_args)
endif()
set(PDI_PROGRAM_SOURCE ${CMAKE_CURRENT_LIST_DIR}/../../examples/${PDI_PROGRAM}/main.c CACHE INTERNAL "")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(${PDI_PROGRAM})

include(elf_loader)
project_elf(${PDI_PROGRAM})

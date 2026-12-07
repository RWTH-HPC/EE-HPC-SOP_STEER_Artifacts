cmake_minimum_required(VERSION 3.13.4)

project(dcb_lib)

find_package(MPI REQUIRED)
find_package(OpenMP REQUIRED)
find_library(NUMA_LIB numa)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${OpenMP_C_FLAGS} -fPIC")

set(DCB_SOURCES
    dcb_common.c
    dcb_core.c
    dcb_opt_routines.c
)

add_library(DCB STATIC ${DCB_SOURCES})
target_link_libraries(DCB PUBLIC ${NUMA_LIB})
target_link_libraries(DCB PUBLIC MPI::MPI_C)
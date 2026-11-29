cmake_minimum_required(VERSION 3.21.0)
project(PerfPortSkeleton VERSION 0.0.1 LANGUAGES CXX C)

# Honor already set CMAKE_CXX_STANDARD.
# Otherwise default to C++20
if(NOT DEFINED CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wno-unknown-pragmas")

#
# Local CMake files
#
include(cmake/helpers.cmake)
include(cmake/git_hash.cmake)

set(USE_KOKKOS_VERSION "5.1.1" CACHE STRING "Kokkos version tag or commit hash")

include(FetchContent)

#
# Kokkos
#
FetchContent_Declare(
  Kokkos
  GIT_REPOSITORY https://github.com/kokkos/kokkos.git
  GIT_TAG        ${USE_KOKKOS_VERSION}
  FIND_PACKAGE_ARGS NAMES Kokkos::kokkos
)
FetchContent_MakeAvailable(Kokkos)

#    
# fmt    
#    
FetchContent_Declare(fmt    
    GIT_REPOSITORY https://github.com/fmtlib/fmt    
    GIT_TAG 11.2.0    
)    
FetchContent_MakeAvailable(fmt)    

#
# MPI
#
# hide deprecated MPICXX bindings
set(MPI_CXX_SKIP_MPICXX ON)
find_package(MPI REQUIRED)

#
# KTune
#
option(KTUNE_WITH_MPI "Enable MPI support in KTune" ON)
FetchContent_Declare(KTune
  GIT_REPOSITORY https://gitlab.jsc.fz-juelich.de/numeriqs-b2/ktune.git
  GIT_TAG        main
  FIND_PACKAGE_ARGS NAMES NuMeriQS::KTune
)
FetchContent_MakeAvailable(KTune)

# 
# Catch2
#
FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.8.1
)
FetchContent_MakeAvailable(Catch2)

configure_file(include/CMake_defs.hpp.in include/CMake_defs.hpp)
set(DEPENDENCIES_LIBS
  Kokkos::kokkos
  MPI::MPI_CXX
  NuMeriQS::KTune
  fmt::fmt
)

enable_testing()
add_subdirectory(tests)
add_subdirectory(benchmarks)

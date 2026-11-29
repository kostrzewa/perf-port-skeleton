#include "mpi_utils.hpp"

#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>
#include <Kokkos_Core.hpp>

extern "C" 
{
#include <mpi.h>
}

TEST_CASE("check that MPI is initialized", "[init]") 
{ 
  int is_initialized = 0;
  MPI_CHECK(MPI_Initialized(&is_initialized));
  CHECK(is_initialized == 1);
}

TEST_CASE("ensure that Kokkos is initialized", "[init]") { CHECK(Kokkos::is_initialized()); } 

int main(int argc, char **argv){
  MPI_CHECK(MPI_Init(&argc, &argv));
  Kokkos::initialize(argc,argv);
  int rval = Catch::Session().run(argc, argv);
  Kokkos::finalize();
  MPI_CHECK(MPI_Finalize());
  return rval;
}

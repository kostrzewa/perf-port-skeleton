#pragma once

#include <stdexcept>

extern "C"
{
#include <mpi.h>
}

/**
 * @brief      Macro to check return value of MPI_* calls
 *
 * @param      mpi_call  The MPI call
 *
 * @throws     std::runtime_error if the status is not MPI_SUCCESS
 */
#define MPI_CHECK(mpi_call)                                                    \
  do {                                                                         \
    int status = mpi_call;                                                     \
    if (status != MPI_SUCCESS) {                                               \
      char err_string[MPI_MAX_ERROR_STRING];                                   \
      int err_len;                                                             \
      MPI_Error_string(status, err_string, &err_len);                          \
      err_string[127] = '\0';                                                  \
      throw(std::runtime_error(err_string));                                   \
    }                                                                          \
  } while (0)


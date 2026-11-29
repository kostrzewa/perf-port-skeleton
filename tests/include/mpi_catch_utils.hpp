#pragma once

#include "catch2/catch_session.hpp"
#include <spdlog/fmt/fmt.h>
#include <vector>
#include <mpi.h>

inline void
mpi_catch_setup(Catch::Session &session, const std::vector<int> &allowed_sizes)
{
  const int nranks = MPI_Comm_size(MPI_COMM_WORLD);
  const int my_rank = MPI_Comm_rank(MPI_COMM_WORLD);

  if (!std::count(allowed_sizes.begin(), allowed_sizes.end(), nranks))
  {
    kronos::Logger::error("This test must be run with {} MPI ranks.", fmt::format("{}", allowed_sizes));
  }

  if (my_rank != 0)
  {
    session.configData().verbosity = Catch::Verbosity::Quiet;
    session.configData().showDurations = Catch::ShowDurations::Never;
    session.configData().defaultColourMode = Catch::ColourMode::None;
    session.configData().defaultOutputFilename = "/dev/null";
  }
}

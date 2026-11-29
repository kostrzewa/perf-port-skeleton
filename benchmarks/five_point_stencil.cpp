#include "five_point_stencil/halo_exchange.hpp"
#include "five_point_stencil/ktune.hpp"
#include "five_point_stencil/options.hpp"
#include "five_point_stencil/stencil.hpp"
#include "mpi_utils.hpp"

#include <Kokkos_Core.hpp>
#include <fmt/format.h>

#include <cstdio>
#include <stdexcept>
#include <utility>

namespace
{
  // Distribute a global lattice size over a Cartesian direction, giving the
  // first `remainder` blocks one extra cell.
  int
  block_size(int global_lattice_size, int nblocks, int block)
  {
    const int base = global_lattice_size / nblocks;
    const int remainder = global_lattice_size % nblocks;
    return base + (block < remainder ? 1 : 0);
  }
} // namespace

int
run_benchmark(int argc, char **argv)
{
  Options options;
  const int parse_result = parse_args(argc, argv, options);
  if (parse_result != 0)
  {
    return parse_result == -2 ? 0 : 1;
  }

  int rank = 0;
  int nranks = 1;
  MPI_CHECK(MPI_Comm_rank(MPI_COMM_WORLD, &rank));
  MPI_CHECK(MPI_Comm_size(MPI_COMM_WORLD, &nranks));

  if (options.m_nx <= 0 || options.m_ny <= 0 || options.m_iters <= 0 || options.m_warmup < 0)
  {
    if (rank == 0)
    {
      fmt::print(
        stderr, "Invalid arguments: nx, ny and iters must be positive and warmup non-negative.\n"
      );
    }
    MPI_Abort(MPI_COMM_WORLD, 1);
  }

  // Choose a balanced 2D rank grid and make both directions periodic. The
  // Cartesian communicator then supplies wrapped neighbors, including
  // self-neighbors when a direction has a single rank.
  int dims[2] = {0, 0};
  MPI_CHECK(MPI_Dims_create(nranks, 2, dims));
  if (options.m_nx < dims[0] || options.m_ny < dims[1])
  {
    if (rank == 0)
    {
      fmt::print(
        stderr,
        "Lattice {} x {} is too small for a {} x {} rank grid.\n",
        options.m_nx,
        options.m_ny,
        dims[0],
        dims[1]
      );
    }
    MPI_Abort(MPI_COMM_WORLD, 1);
  }

  int periods[2] = {1, 1};
  MPI_Comm cart_comm = MPI_COMM_NULL;
  MPI_CHECK(MPI_Cart_create(MPI_COMM_WORLD, 2, dims, periods, 0, &cart_comm));

  int cart_rank = 0;
  int coords[2] = {0, 0};
  MPI_CHECK(MPI_Comm_rank(cart_comm, &cart_rank));
  MPI_CHECK(MPI_Cart_coords(cart_comm, cart_rank, 2, coords));

  int left = MPI_PROC_NULL;
  int right = MPI_PROC_NULL;
  int up = MPI_PROC_NULL;
  int down = MPI_PROC_NULL;
  MPI_CHECK(MPI_Cart_shift(cart_comm, 0, 1, &left, &right));
  MPI_CHECK(MPI_Cart_shift(cart_comm, 1, 1, &up, &down));

  const int local_nx = block_size(options.m_nx, dims[0], coords[0]);
  const int local_ny = block_size(options.m_ny, dims[1], coords[1]);

  const Geometry geometry {local_nx, local_ny, left, right, up, down, cart_comm};
  HaloBuffers buffers(geometry);

  // One ghost layer on each side; the interior is [1, local_nx] x [1, local_ny].
  view_type u("u", local_ny + 2, local_nx + 2);
  view_type v("v", local_ny + 2, local_nx + 2);
  // A constant field is sufficient for timing and keeps the damped iteration
  // bounded.
  Kokkos::deep_copy(u, 1.0);
  Kokkos::deep_copy(v, 1.0);

  const Kokkos::MDRangePolicy<Kokkos::Rank<2>> policy({1, 1}, {local_ny + 1, local_nx + 1});

  auto apply_stencil = [&]()
  {
    exchange_halos(u, geometry, buffers);
    KTune::parallel_for("five_point_stencil", policy, FivePointStencil(u, v));
    Kokkos::fence();
    std::swap(u, v);
  };

  // Warm up to trigger KTune's one-time tuning and to stabilize caches.
  for (int i = 0; i < options.m_warmup; ++i)
  {
    apply_stencil();
  }

  // The timed region includes the halo exchange, so the reported GFlop/s
  // reflects the full stencil application rather than the kernel alone.
  MPI_CHECK(MPI_Barrier(MPI_COMM_WORLD));
  Kokkos::Timer timer;
  for (int i = 0; i < options.m_iters; ++i)
  {
    apply_stencil();
  }
  Kokkos::fence();
  const double local_time = timer.seconds();

  // Use the slowest rank so the reported time is the wall-clock cost of one
  // application across the whole job.
  double max_time = 0.0;
  MPI_CHECK(MPI_Reduce(&local_time, &max_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD));

  if (rank == 0)
  {
    const double global_points
      = static_cast<double>(options.m_nx) * static_cast<double>(options.m_ny);
    const double time_per_application = max_time / options.m_iters;
    const double gflops = global_points * options.m_iters * FLOPS_PER_POINT / (max_time * 1.0e9);

    fmt::print("Five-point stencil benchmark\n");
    fmt::print("  lattice: {} x {}\n", options.m_nx, options.m_ny);
    fmt::print("  grid: {} x {}\n", dims[0], dims[1]);
    fmt::print("  local lattice (rank 0): {} x {}\n", local_nx, local_ny);
    fmt::print("  MPI ranks: {}\n", nranks);
    fmt::print("  execution space: {}\n", Kokkos::DefaultExecutionSpace::name());
    fmt::print("  iterations: {} (warmup: {})\n", options.m_iters, options.m_warmup);
    fmt::print("  flops per point: {}\n", FLOPS_PER_POINT);
    fmt::print("  time per stencil application: {:.6e} s\n", time_per_application);
    fmt::print("  GFlop/s: {:.3f}\n", gflops);
  }

  MPI_CHECK(MPI_Comm_free(&cart_comm));
  return 0;
}

int
main(int argc, char **argv)
{
  // MPI must be initialized before KTune so it can detect the rank count for
  // distributed tuning.
  MPI_CHECK(MPI_Init(&argc, &argv));
  Kokkos::initialize(argc, argv);

  int rval = 0;
  try
  {
    // KTune requires Kokkos to be initialized first.
    KTune::initialize();
    rval = run_benchmark(argc, argv);
  }
  catch (const std::exception &e)
  {
    fmt::print(stderr, "Error: {}\n", e.what());
    MPI_Abort(MPI_COMM_WORLD, 1);
  }

  Kokkos::finalize();
  MPI_CHECK(MPI_Finalize());
  return rval;
}

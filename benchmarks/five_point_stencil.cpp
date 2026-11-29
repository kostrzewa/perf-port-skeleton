#include "mpi_utils.hpp"

#include <Kokkos_Core.hpp>
#include <numeric>
#include <KTune/KTune.hpp>
#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <getopt.h>
#include <stdexcept>
#include <utility>

using view_type = Kokkos::View<double **>;

constexpr double FLOPS_PER_POINT = 8.0;

struct Options
{
  int m_nx = 1024;
  int m_ny = 1024;
  int m_iters = 100;
  int m_warmup = 10;
};

struct FivePointStencil
{
  view_type m_u;
  view_type m_v;

  FivePointStencil(view_type u, view_type v) : m_u(u), m_v(v) { }

  KOKKOS_INLINE_FUNCTION void
  operator()(int r, int c) const
  {
    const double center = m_u(r, c);
    m_v(r, c) = center
      + 0.1 * (m_u(r, c - 1) + m_u(r, c + 1) + m_u(r - 1, c) + m_u(r + 1, c) - 4.0 * center);
  }
};

int
block_size(int global_size, int nblocks, int block)
{
  const int base = global_size / nblocks;
  const int remainder = global_size % nblocks;
  return base + (block < remainder ? 1 : 0);
}

void
print_help()
{
  fmt::print(
    "Usage: five_point_stencil [options]\n"
    "  -x, --nx <N>      global x extent (default: 1024)\n"
    "  -y, --ny <N>      global y extent (default: 1024)\n"
    "  -i, --iters <N>   timed iterations (default: 100)\n"
    "  -w, --warmup <N>  warmup iterations (default: 10)\n"
    "  -h, --help        print this message\n"
    "Hint: use --kokkos-help to see Kokkos command line options.\n"
  );
}

int
parse_args(int argc, char **argv, Options &options)
{
  static struct option long_options[] = {
    {"nx", required_argument, nullptr, 'x'},
    {"ny", required_argument, nullptr, 'y'},
    {"iters", required_argument, nullptr, 'i'},
    {"warmup", required_argument, nullptr, 'w'},
    {"help", no_argument, nullptr, 'h'},
    {nullptr, 0, nullptr, 0}
  };

  int c;
  int option_index = 0;
  while ((c = getopt_long(argc, argv, "x:y:i:w:h", long_options, &option_index)) != -1)
  {
    switch (c)
    {
    case 'x': options.m_nx = std::atoi(optarg); break;
    case 'y': options.m_ny = std::atoi(optarg); break;
    case 'i': options.m_iters = std::atoi(optarg); break;
    case 'w': options.m_warmup = std::atoi(optarg); break;
    case 'h': print_help(); return -2;
    default: print_help(); return -1;
    }
  }
  return 0;
}

int
run(int argc, char **argv)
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

  int dims[2] = {0, 0};
  MPI_CHECK(MPI_Dims_create(nranks, 2, dims));
  if (options.m_nx < dims[0] || options.m_ny < dims[1])
  {
    if (rank == 0)
    {
      fmt::print(
        stderr,
        "Grid {} x {} is too small for a {} x {} rank decomposition.\n",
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

  view_type u("u", local_ny + 2, local_nx + 2);
  view_type v("v", local_ny + 2, local_nx + 2);
  Kokkos::deep_copy(u, 1.0);
  Kokkos::deep_copy(v, 1.0);

  using buffer_type = Kokkos::View<double *, Kokkos::DefaultExecutionSpace::memory_space>;
  buffer_type send_left("send_left", local_ny);
  buffer_type recv_left("recv_left", local_ny);
  buffer_type send_right("send_right", local_ny);
  buffer_type recv_right("recv_right", local_ny);
  buffer_type send_up("send_up", local_nx);
  buffer_type recv_up("recv_up", local_nx);
  buffer_type send_down("send_down", local_nx);
  buffer_type recv_down("recv_down", local_nx);

  auto exchange_halos = [&]()
  {
    Kokkos::deep_copy(send_left, Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), 1));
    Kokkos::deep_copy(send_right, Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), local_nx));
    Kokkos::deep_copy(send_up, Kokkos::subview(u, 1, Kokkos::make_pair(1, local_nx + 1)));
    Kokkos::deep_copy(send_down, Kokkos::subview(u, local_ny, Kokkos::make_pair(1, local_nx + 1)));

    MPI_CHECK(MPI_Sendrecv(
      send_left.data(),
      local_ny,
      MPI_DOUBLE,
      left,
      0,
      recv_right.data(),
      local_ny,
      MPI_DOUBLE,
      right,
      0,
      cart_comm,
      MPI_STATUS_IGNORE
    ));
    MPI_CHECK(MPI_Sendrecv(
      send_right.data(),
      local_ny,
      MPI_DOUBLE,
      right,
      1,
      recv_left.data(),
      local_ny,
      MPI_DOUBLE,
      left,
      1,
      cart_comm,
      MPI_STATUS_IGNORE
    ));
    MPI_CHECK(MPI_Sendrecv(
      send_up.data(),
      local_nx,
      MPI_DOUBLE,
      up,
      2,
      recv_down.data(),
      local_nx,
      MPI_DOUBLE,
      down,
      2,
      cart_comm,
      MPI_STATUS_IGNORE
    ));
    MPI_CHECK(MPI_Sendrecv(
      send_down.data(),
      local_nx,
      MPI_DOUBLE,
      down,
      3,
      recv_up.data(),
      local_nx,
      MPI_DOUBLE,
      up,
      3,
      cart_comm,
      MPI_STATUS_IGNORE
    ));

    Kokkos::deep_copy(Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), 0), recv_left);
    Kokkos::deep_copy(
      Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), local_nx + 1), recv_right
    );
    Kokkos::deep_copy(Kokkos::subview(u, 0, Kokkos::make_pair(1, local_nx + 1)), recv_up);
    Kokkos::deep_copy(
      Kokkos::subview(u, local_ny + 1, Kokkos::make_pair(1, local_nx + 1)), recv_down
    );
  };

  const Kokkos::MDRangePolicy<Kokkos::Rank<2>> policy({1, 1}, {local_ny + 1, local_nx + 1});

  auto apply_stencil = [&]()
  {
    exchange_halos();
    KTune::parallel_for("five_point_stencil", policy, FivePointStencil(u, v));
    Kokkos::fence();
    std::swap(u, v);
  };

  for (int i = 0; i < options.m_warmup; ++i)
  {
    apply_stencil();
  }

  MPI_CHECK(MPI_Barrier(MPI_COMM_WORLD));
  Kokkos::Timer timer;
  for (int i = 0; i < options.m_iters; ++i)
  {
    apply_stencil();
  }
  Kokkos::fence();
  const double local_time = timer.seconds();

  double max_time = 0.0;
  MPI_CHECK(MPI_Reduce(&local_time, &max_time, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD));

  if (rank == 0)
  {
    const double global_points
      = static_cast<double>(options.m_nx) * static_cast<double>(options.m_ny);
    const double time_per_application = max_time / options.m_iters;
    const double gflops = global_points * options.m_iters * FLOPS_PER_POINT / (max_time * 1.0e9);

    fmt::print("Five-point stencil benchmark\n");
    fmt::print("  grid: {} x {}\n", options.m_nx, options.m_ny);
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
  MPI_CHECK(MPI_Init(&argc, &argv));
  Kokkos::initialize(argc, argv);

  int rval = 0;
  try
  {
    KTune::initialize();
    rval = run(argc, argv);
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

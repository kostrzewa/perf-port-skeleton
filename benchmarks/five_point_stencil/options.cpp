#include "five_point_stencil/options.hpp"

#include <fmt/format.h>

#include <cstdio>
#include <cstdlib>
#include <getopt.h>

void
print_help()
{
  fmt::print(
    "Usage: five_point_stencil [options]\n"
    "  -x, --nx <N>      global x lattice size (default: 1024)\n"
    "  -y, --ny <N>      global y lattice size (default: 1024)\n"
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

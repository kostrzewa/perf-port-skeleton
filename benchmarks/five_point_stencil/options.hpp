#pragma once

// Command-line configuration. The defaults are large enough to amortize the
// halo exchange on a typical CPU or GPU.
struct Options
{
  int m_nx = 1024;
  int m_ny = 1024;
  int m_iters = 100;
  int m_warmup = 10;
};

void
print_help();

// Returns 0 on success, -2 when help was requested, and -1 on invalid input.
int
parse_args(int argc, char **argv, Options &options);

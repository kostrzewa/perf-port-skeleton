#pragma once

#include "five_point_stencil/types.hpp"
#include "mpi_utils.hpp"

// Local block geometry and its periodic neighbors. The Cartesian communicator
// owns the periodic topology, so the neighbor ranks already wrap around at the
// global boundaries.
struct Geometry
{
  int m_local_nx;
  int m_local_ny;
  int m_left;
  int m_right;
  int m_up;
  int m_down;
  MPI_Comm m_cart_comm;
};

// Contiguous staging buffers for the four halo exchanges. They live in the
// default execution space memory space so the same code works on host and
// device backends; MPI is assumed to be GPU-aware when that space is on a
// device.
struct HaloBuffers
{
  buffer_type m_send_left;
  buffer_type m_recv_left;
  buffer_type m_send_right;
  buffer_type m_recv_right;
  buffer_type m_send_up;
  buffer_type m_recv_up;
  buffer_type m_send_down;
  buffer_type m_recv_down;

  explicit HaloBuffers(const Geometry &geometry);
};

// Exchange one layer of ghost cells in all four directions. The five-point
// stencil only needs face neighbors, so corner ghost cells are never filled.
void
exchange_halos(view_type u, const Geometry &geometry, HaloBuffers &buffers);

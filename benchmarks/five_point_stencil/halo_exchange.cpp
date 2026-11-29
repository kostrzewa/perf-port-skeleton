#include "five_point_stencil/halo_exchange.hpp"

HaloBuffers::HaloBuffers(const Geometry &geometry) :
  m_send_left("send_left", geometry.m_local_ny), m_recv_left("recv_left", geometry.m_local_ny),
  m_send_right("send_right", geometry.m_local_ny), m_recv_right("recv_right", geometry.m_local_ny),
  m_send_up("send_up", geometry.m_local_nx), m_recv_up("recv_up", geometry.m_local_nx),
  m_send_down("send_down", geometry.m_local_nx), m_recv_down("recv_down", geometry.m_local_nx)
{
}

void
exchange_halos(view_type u, const Geometry &geometry, HaloBuffers &buffers)
{
  const int local_nx = geometry.m_local_nx;
  const int local_ny = geometry.m_local_ny;

  // Pack the interior boundary columns/rows into contiguous buffers. The
  // device views may be strided in the halo direction, which MPI cannot send
  // directly.
  Kokkos::deep_copy(buffers.m_send_left, Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), 1));
  Kokkos::deep_copy(
    buffers.m_send_right, Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), local_nx)
  );
  Kokkos::deep_copy(buffers.m_send_up, Kokkos::subview(u, 1, Kokkos::make_pair(1, local_nx + 1)));
  Kokkos::deep_copy(
    buffers.m_send_down, Kokkos::subview(u, local_ny, Kokkos::make_pair(1, local_nx + 1))
  );

  // Each direction uses its own tag so that a dimension with one or two ranks
  // (where the left and right neighbor are the same rank) still matches the
  // intended send/receive pair.
  MPI_CHECK(MPI_Sendrecv(
    buffers.m_send_left.data(),
    local_ny,
    MPI_DOUBLE,
    geometry.m_left,
    0,
    buffers.m_recv_right.data(),
    local_ny,
    MPI_DOUBLE,
    geometry.m_right,
    0,
    geometry.m_cart_comm,
    MPI_STATUS_IGNORE
  ));
  MPI_CHECK(MPI_Sendrecv(
    buffers.m_send_right.data(),
    local_ny,
    MPI_DOUBLE,
    geometry.m_right,
    1,
    buffers.m_recv_left.data(),
    local_ny,
    MPI_DOUBLE,
    geometry.m_left,
    1,
    geometry.m_cart_comm,
    MPI_STATUS_IGNORE
  ));
  MPI_CHECK(MPI_Sendrecv(
    buffers.m_send_up.data(),
    local_nx,
    MPI_DOUBLE,
    geometry.m_up,
    2,
    buffers.m_recv_down.data(),
    local_nx,
    MPI_DOUBLE,
    geometry.m_down,
    2,
    geometry.m_cart_comm,
    MPI_STATUS_IGNORE
  ));
  MPI_CHECK(MPI_Sendrecv(
    buffers.m_send_down.data(),
    local_nx,
    MPI_DOUBLE,
    geometry.m_down,
    3,
    buffers.m_recv_up.data(),
    local_nx,
    MPI_DOUBLE,
    geometry.m_up,
    3,
    geometry.m_cart_comm,
    MPI_STATUS_IGNORE
  ));

  // Scatter the received values into the ghost columns/rows.
  Kokkos::deep_copy(Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), 0), buffers.m_recv_left);
  Kokkos::deep_copy(
    Kokkos::subview(u, Kokkos::make_pair(1, local_ny + 1), local_nx + 1), buffers.m_recv_right
  );
  Kokkos::deep_copy(Kokkos::subview(u, 0, Kokkos::make_pair(1, local_nx + 1)), buffers.m_recv_up);
  Kokkos::deep_copy(
    Kokkos::subview(u, local_ny + 1, Kokkos::make_pair(1, local_nx + 1)), buffers.m_recv_down
  );
}

#pragma once

#include "five_point_stencil/types.hpp"

// Damped Jacobi update of the five-point Laplacian: four neighbor loads, four
// additions, two multiplications and one subtraction/add.
constexpr double FLOPS_PER_POINT = 8.0;

// Damped Jacobi update for the five-point Laplacian. The damping factor keeps
// repeated applications stable, and the one-cell ghost layer is sufficient
// because the stencil only reaches face neighbors.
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

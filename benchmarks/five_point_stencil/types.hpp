#pragma once

#include <Kokkos_Core.hpp>

using view_type = Kokkos::View<double **>;
using buffer_type = Kokkos::View<double *, Kokkos::DefaultExecutionSpace::memory_space>;

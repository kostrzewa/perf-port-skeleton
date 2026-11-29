#pragma once

// KTune uses std::iota without including <numeric>; include it first so this
// translation unit does not depend on include order.
#include <numeric>
#include <KTune/KTune.hpp>

#pragma once
#include <array>
#include <cstdlib>

namespace spatial {
inline constexpr std::array<int,9> kernel(bool edges) noexcept {
    return {0,-1,0,-1,edges ? 4 : 5,-1,0,-1,0};
}
inline constexpr int accumulate(bool edges, int c, int l, int r, int u, int d) noexcept {
    return kernel(edges)[4]*c - l - r - u - d;
}
inline int finish(bool edges, int value) noexcept { return edges ? std::abs(value) : value; }
}

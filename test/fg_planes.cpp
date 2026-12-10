#include "../src/fg_planes.h"
constexpr auto neo = fg_planes(10000.f, 0.05f, true);
static_assert(neo.nearZ == 0.05f && neo.farZ == 10000.f);
static_assert(fg_planes(.05f, 10000.f, true).nearZ == .05f);
static_assert(fg_planes(.05f, 10000.f, false).farZ == 10000.f);
static_assert(fg_planes(.05f, 0.f, true).nearZ == .05f);
int main() {}

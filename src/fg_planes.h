#pragma once

struct FgPlanes { float nearZ, farZ; };

constexpr FgPlanes fg_planes(float first, float second, bool inverted) {
    // Reversed-Z callers can pass projection endpoints in far-to-near order.
    if (inverted && second > 0.0f && first > second) return {second, first};
    float nearZ = first > 0.0f ? first : 0.1f;
    return {nearZ, second > nearZ ? second : 1e6f};
}

// Small math and colour helpers (see Utils.hpp).

#include "Utils.hpp"

std::mt19937 rng((unsigned)time(nullptr));

float frand(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

int irand(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }

float Smooth(float x) { x = Clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }

uint32_t hash3(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return h;
}

float hashf(uint32_t a, uint32_t b, uint32_t c) { return (hash3(a, b, c) & 0xFFFFFF) / float(0xFFFFFF); }

Color Mix(Color a, Color b, float t) {
    t = Clamp(t, 0.f, 1.f);
    return Color{(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                 (unsigned char)(a.b + (b.b - a.b) * t), 255};
}

Color Shade(Color c, float f) {
    return Color{(unsigned char)Clamp(c.r * f, 0.f, 255.f), (unsigned char)Clamp(c.g * f, 0.f, 255.f),
                 (unsigned char)Clamp(c.b * f, 0.f, 255.f), c.a};
}

float WrapAngle(float a) {
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

// Small math and color helpers used everywhere.
#ifndef BB_CORE_UTILS_HPP
#define BB_CORE_UTILS_HPP

#include "types.hpp"

extern std::mt19937 rng;

float    frand(float a, float b);
int      irand(int a, int b);
float    Smooth(float x);
uint32_t hash3(uint32_t a, uint32_t b, uint32_t c);
float    hashf(uint32_t a, uint32_t b, uint32_t c);
Color    Mix(Color a, Color b, float t);
Color    Shade(Color c, float f);
float    WrapAngle(float a);

#endif

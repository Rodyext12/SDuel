// Small math and color helpers used everywhere.
#ifndef BB_CORE_UTILS_HPP
#define BB_CORE_UTILS_HPP

#include "types.hpp"

extern std::mt19937 rng;   // the game's random number generator (seeded at startup)

float    frand(float a, float b);                       // a random float from a to b
int      irand(int a, int b);                           // a random int from a to b, both included
float    Smooth(float x);                               // smoothstep: eases 0..1 in and out (x is clamped to 0..1)
uint32_t hash3(uint32_t a, uint32_t b, uint32_t c);     // mixes three numbers into one well-scrambled number (same input, same output)
float    hashf(uint32_t a, uint32_t b, uint32_t c);     // hash3 as a float from 0 to 1, for "random" values that never change
Color    Mix(Color a, Color b, float t);                // blend from a (t = 0) to b (t = 1)
Color    Shade(Color c, float f);                       // multiply a color's brightness by f (alpha unchanged)
float    WrapAngle(float a);                            // bring an angle into -PI..PI

#endif

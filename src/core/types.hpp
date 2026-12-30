// Shared includes for every file in the game: raylib and the standard library bits we use.
#ifndef BB_CORE_TYPES_HPP
#define BB_CORE_TYPES_HPP

// raylib is downloaded into the build folder, which has a different name on every machine (build/ on Linux,
// out/build/x64-Debug/ in Visual Studio), so CMake tells the compiler where it is instead of a path here.

#if 1   // the normal way: CMake points the compiler at raylib
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#endif

#if 0   // Antoine's alternative: straight from the build/ folder, for editors that can't find raylib. chud (me)((antoine))
#include "../../build/_deps/raylib-src/src/raylib.h"
#include "../../build/_deps/raylib-src/src/raymath.h"
#include "../../build/_deps/raylib-src/src/rlgl.h"
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#endif

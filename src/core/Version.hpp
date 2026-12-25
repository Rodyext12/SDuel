// Which version of the game this is. Online, the host only lets in players with exactly the same version,
// so two copies built from different code can't end up in the same match.
//  - GAME_VERSION: the version people see. Raise it when you release something new.
//  - BB_BUILD_ID: the Git commit this copy was built from (filled in automatically by CMake), or "unknown".
#ifndef BB_CORE_VERSION_HPP
#define BB_CORE_VERSION_HPP

#include <string>

#include "build_id.hpp"  // generated into the build folder by cmake/BuildId.cmake

#define GAME_VERSION "1.6"

// "1.5 (a1b2c3d4)", shown in the menus and compared when joining.
inline std::string VersionString() { return std::string(GAME_VERSION) + " (" + BB_BUILD_ID + ")"; }

// Same game version, and same commit when both copies know theirs. A copy built without Git ("unknown")
// is only checked on GAME_VERSION.
inline bool SameVersion(const std::string& gameVersion, const std::string& buildId) {
    if (gameVersion != GAME_VERSION) return false;
    if (buildId == "unknown" || std::string(BB_BUILD_ID) == "unknown") return true;
    return buildId == BB_BUILD_ID;
}

#endif

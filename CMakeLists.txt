cmake_minimum_required(VERSION 3.18)
project(BoltAndBlade CXX C)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Libraries are downloaded automatically the first time you configure.
include(FetchContent)

# raylib: graphics, input, windows
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5
  GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(raylib)

# Builds with Visual Studio on Windows, GCC/Clang on Linux, and MinGW-w64 from Linux for Windows
# (see cmake/mingw-w64.cmake).

# --- Steamworks SDK (online play) ---
# Valve's license doesn't let us download it automatically, so it has to be on your PC. Either:
#   - unzip it so this exists: steamworks_sdk/sdk/public/steam/steam_api.h   (next to this file), or
#   - leave the steamworks_sdk_XXX.zip in this folder or the folder above it, and it gets unzipped for you.
set(STEAMWORKS_DIR "${CMAKE_SOURCE_DIR}/steamworks_sdk/sdk")
if(NOT EXISTS "${STEAMWORKS_DIR}/public/steam/steam_api.h")
  file(GLOB _sdk_zips "${CMAKE_SOURCE_DIR}/steamworks_sdk*.zip" "${CMAKE_SOURCE_DIR}/../steamworks_sdk*.zip")
  if(_sdk_zips)
    list(SORT _sdk_zips)
    list(GET _sdk_zips -1 _sdk_zip)   # the newest version if there are several
    message(STATUS "Unzipping ${_sdk_zip} into steamworks_sdk/")
    file(ARCHIVE_EXTRACT INPUT "${_sdk_zip}" DESTINATION "${CMAKE_SOURCE_DIR}/steamworks_sdk")
  endif()
endif()
if(NOT EXISTS "${STEAMWORKS_DIR}/public/steam/steam_api.h")
  message(FATAL_ERROR
    "\nSteamworks SDK not found (it isn't in the repo; everyone downloads their own copy, it's free).\n"
    "  1. Sign in at https://partner.steamgames.com and download the Steamworks SDK zip.\n"
    "  2. Put the zip in ${CMAKE_SOURCE_DIR}\n"
    "     (or unzip it so that ${STEAMWORKS_DIR}/public/steam/steam_api.h exists).\n"
    "  3. Run cmake again.\n"
    "See \"Before you build\" in README.md.\n")
endif()

set(_steam_bin "${STEAMWORKS_DIR}/redistributable_bin")
if(WIN32)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(STEAM_DLL "${_steam_bin}/win64/steam_api64.dll")
    set(STEAM_LIB "${_steam_bin}/win64/steam_api64.lib")
  else()
    set(STEAM_DLL "${_steam_bin}/steam_api.dll")
    set(STEAM_LIB "${_steam_bin}/steam_api.lib")
  endif()
  if(MINGW)
    set(STEAM_LIB "${STEAM_DLL}")   # MinGW's linker reads the DLL directly; the .lib is made for Visual Studio
  endif()
elseif(APPLE)
  set(STEAM_LIB "${_steam_bin}/osx/libsteam_api.dylib")
  set(STEAM_DLL "${STEAM_LIB}")
else()
  set(STEAM_LIB "${_steam_bin}/linux64/libsteam_api.so")
  set(STEAM_DLL "${STEAM_LIB}")
endif()

# App 480 is Valve's public test app ("Spacewar"). Swap in your own App ID if the game ever goes on Steam.
set(STEAM_APP_ID 480 CACHE STRING "Steam App ID")
file(WRITE "${CMAKE_BINARY_DIR}/steam_appid.txt" "${STEAM_APP_ID}")

add_executable(BoltAndBlade
  src/core/AudioManager.cpp
  src/main.cpp
  src/core/Utils.cpp
  src/game/Bots.cpp
  src/game/Coach.cpp
  src/game/Combat.cpp
  src/game/Fighter.cpp
  src/game/Game.cpp
  src/game/KillCam.cpp
  src/game/PlayerInput.cpp
  src/game/Rounds.cpp
  src/lobby/Lobby.cpp
  src/net/Client.cpp
  src/net/Host.cpp
  src/net/Interp.cpp
  src/net/Multiplayer.cpp
  src/net/net_transport.cpp
  src/range/Range.cpp
  src/render/Characters.cpp
  src/render/Scene.cpp
  src/render/ViewModel.cpp
  src/render/WeaponModels.cpp
  src/save/Profile.cpp
  src/skins/Skins.cpp
  src/ui/Hud.cpp
  src/ui/Menus.cpp
  src/ui/MultiplayerMenu.cpp
  src/ui/Widgets.cpp
  src/world/World.cpp
  src/world/Maps.cpp
  src/world/Nav.cpp)
# The build id (Git commit) for the version check in multiplayer; see src/core/Version.hpp.
set(BB_GEN_DIR "${CMAKE_BINARY_DIR}/generated")
add_custom_target(bb_build_id
  COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${CMAKE_SOURCE_DIR} -DOUT_FILE=${BB_GEN_DIR}/build_id.hpp -P ${CMAKE_SOURCE_DIR}/cmake/BuildId.cmake
  BYPRODUCTS ${BB_GEN_DIR}/build_id.hpp
  COMMENT "Checking the build id")
add_dependencies(BoltAndBlade bb_build_id)
target_include_directories(BoltAndBlade PRIVATE "${BB_GEN_DIR}")

# The game's own files include each other by path relative to themselves (e.g. "../net/Client.hpp"),
# so they need no include folder. Only the libraries do:
target_include_directories(BoltAndBlade PRIVATE "${STEAMWORKS_DIR}/public")
target_link_libraries(BoltAndBlade PRIVATE raylib "${STEAM_LIB}")
if(WIN32)
  target_link_libraries(BoltAndBlade PRIVATE opengl32 gdi32 winmm)
endif()
if(MINGW)
  # Put MinGW's C++ runtime inside the .exe, so it runs on Windows PCs that don't have MinGW installed.
  target_link_options(BoltAndBlade PRIVATE -static -static-libgcc -static-libstdc++)
endif()
# For builds you hand out: no console window behind the game (configure with -DBB_NO_CONSOLE=ON).
# Left off normally, because the console shows the game's log, which helps when something goes wrong.
option(BB_NO_CONSOLE "Windows: no console window behind the game" OFF)
if(BB_NO_CONSOLE AND WIN32)
  if(MINGW)
    target_link_options(BoltAndBlade PRIVATE -mwindows)
  elseif(MSVC)
    set_target_properties(BoltAndBlade PROPERTIES WIN32_EXECUTABLE ON)
    target_link_options(BoltAndBlade PRIVATE /ENTRY:mainCRTStartup)
  endif()
endif()
if(UNIX AND NOT APPLE)
  set_target_properties(BoltAndBlade PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
# The Steam library, steam_appid.txt, the weapon models (assets/models) and the skins (assets/skins), the maps
# (assets/maps) and the charms (assets/charms) have to sit next to the game.
add_custom_command(TARGET BoltAndBlade POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets/models" "$<TARGET_FILE_DIR:BoltAndBlade>/assets/models"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets/skins" "$<TARGET_FILE_DIR:BoltAndBlade>/assets/skins"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets/maps" "$<TARGET_FILE_DIR:BoltAndBlade>/assets/maps"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets/charms" "$<TARGET_FILE_DIR:BoltAndBlade>/assets/charms"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${STEAM_DLL}" "$<TARGET_FILE_DIR:BoltAndBlade>"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_BINARY_DIR}/steam_appid.txt" "$<TARGET_FILE_DIR:BoltAndBlade>")
if(APPLE)
  target_link_libraries(BoltAndBlade PRIVATE "-framework IOKit" "-framework Cocoa" "-framework OpenGL")
endif()

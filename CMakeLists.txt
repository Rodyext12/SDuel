cmake_minimum_required(VERSION 3.18)
project(SniperDuels CXX C)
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

# ENet: reliable UDP networking for multiplayer
FetchContent_Declare(enet
  GIT_REPOSITORY https://github.com/lsalzman/enet.git
  GIT_TAG v1.3.18
  GIT_SHALLOW TRUE)

# miniupnpc: asks the host's router to open the game port (UPnP)
set(UPNPC_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(UPNPC_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(UPNPC_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(UPNPC_BUILD_SAMPLE OFF CACHE BOOL "" FORCE)
set(UPNPC_NO_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(miniupnpc
  GIT_REPOSITORY https://github.com/miniupnp/miniupnp.git
  GIT_TAG miniupnpc_2_3_3
  GIT_SHALLOW TRUE
  SOURCE_SUBDIR miniupnpc)

# Monocypher: small, audited crypto library used to encrypt all multiplayer traffic
FetchContent_Declare(monocypher
  GIT_REPOSITORY https://github.com/LoupVaillant/Monocypher.git
  GIT_TAG 4.0.2
  GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(raylib enet miniupnpc monocypher)
add_library(monocypher STATIC ${monocypher_SOURCE_DIR}/src/monocypher.c)
target_include_directories(monocypher PUBLIC ${monocypher_SOURCE_DIR}/src)

add_executable(SniperDuels
  src/main.cpp
  src/core/Utils.cpp
  src/game/Bots.cpp
  src/game/Coach.cpp
  src/game/Combat.cpp
  src/game/Fighter.cpp
  src/game/Game.cpp
  src/game/PlayerInput.cpp
  src/game/Rounds.cpp
  src/lobby/Lobby.cpp
  src/net/Client.cpp
  src/net/Host.cpp
  src/net/Multiplayer.cpp
  src/net/net_transport.cpp
  src/range/Range.cpp
  src/render/Characters.cpp
  src/render/Scene.cpp
  src/render/ViewModel.cpp
  src/save/Profile.cpp
  src/skins/Skins.cpp
  src/ui/Hud.cpp
  src/ui/Menus.cpp
  src/ui/MultiplayerMenu.cpp
  src/ui/Widgets.cpp
  src/world/World.cpp)
# Every file includes its headers relative to src/, e.g. #include "game/Bots.hpp"
target_include_directories(SniperDuels PRIVATE src)
target_include_directories(SniperDuels PRIVATE ${enet_SOURCE_DIR}/include)
target_link_libraries(SniperDuels PRIVATE raylib enet libminiupnpc-static monocypher)
if(WIN32)
  target_link_libraries(SniperDuels PRIVATE opengl32 ws2_32 winmm iphlpapi)
endif()
if(APPLE)
  target_link_libraries(SniperDuels PRIVATE "-framework IOKit" "-framework Cocoa" "-framework OpenGL")
endif()

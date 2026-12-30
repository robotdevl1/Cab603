cmake_minimum_required(VERSION 3.20)
project(Cab603 CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g")
# a*b+c never fused into one rounding: the interpreter and the translated
# code (MIR, which does not fuse) must give the same results on any CPU
add_compile_options(-ffp-contract=off)
# Windows (cross-compiled with MinGW-w64: core/tools/build_windows.sh): no min/max
# macros from windows.h; everything linked in, so the .exe needs no MinGW DLLs
if(WIN32)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _USE_MATH_DEFINES)
  add_link_options(-static)
endif()

option(D2_FETCH_SDL "Fetch and build SDL3 (static) instead of the system's" OFF)
# only cab603_headless (no SDL, no window): the Android board checks (core/tools/build_android.sh)
option(D2_HEADLESS_ONLY "Build only cab603_headless, without SDL" OFF)

# ---- the core (core603: its own repository, a submodule at core/; TECHNICAL 18 "phase 2").
# -DCORE_DIR=../core603 builds against a working checkout of it while changing both.
set(CORE_DIR ${CMAKE_SOURCE_DIR}/core CACHE PATH "core603's folder (default: the submodule core/)")
if(NOT EXISTS ${CORE_DIR}/CMakeLists.txt)
  message(FATAL_ERROR "core603 not found at ${CORE_DIR}: git submodule update --init")
endif()
if(NOT ANDROID)
  enable_testing()   # before the core: its core603_tests is run by ctest here too
endif()
add_subdirectory(${CORE_DIR} core603)
set(WIN_RC ${CORE603_WIN_RC})

# ---- MAME's ROM set tables (tools/romsets.json, BSD-3 data) built into the program
set(ROMSETS_C ${CMAKE_BINARY_DIR}/romsets_json.c)
add_custom_command(OUTPUT ${ROMSETS_C}
  COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_SOURCE_DIR}/tools/romsets.json -DOUT=${ROMSETS_C} -DNAME=romsets_json -P ${CORE_DIR}/tools/embed.cmake
  DEPENDS ${CMAKE_SOURCE_DIR}/tools/romsets.json ${CORE_DIR}/tools/embed.cmake COMMENT "embedding romsets.json")

# ---- the program's version (tools/version.cmake; src/version.h): checked on every build,
# the source rewritten only when it changed
set(CAB603_VERSION "" CACHE STRING "the program's version (empty: CAB603_VERSION from the environment, else git describe)")
set(VERSION_CPP ${CMAKE_BINARY_DIR}/version.cpp)
add_custom_target(version_cpp
  COMMAND ${CMAKE_COMMAND} -DOUT=${VERSION_CPP} -DSRC=${CMAKE_SOURCE_DIR} -DVERSION=${CAB603_VERSION} -DVERSION_ENV=CAB603_VERSION -DVERSION_FUNC=cab603_version -P ${CORE_DIR}/tools/version.cmake
  BYPRODUCTS ${VERSION_CPP} COMMENT "the program's version")

# ---- Cab603's games on the core (src/games/): Daytona 2's parts (the dome, light bake,
# HUD spread, its EEPROM and patches), Scud's (the graft, bowling, scenery packs, course
# pictures), linked play (src/net/) and the program's version
add_library(cab603_game STATIC
  src/games/scud/scud_graft.cpp
  src/games/scud/scud_bowling.cpp
  src/games/scud/scud_signs.cpp
  src/games/scud/scenery_packs.cpp
  src/games/scud/course_pictures.cpp
  src/games/daytona/d2_board.cpp
  src/games/daytona/dome.cpp
  src/games/daytona/race_extras.cpp
  src/games/daytona/light_bake.cpp
  src/games/daytona/hud_spread.cpp
  src/games/cab_settings.cpp
  src/games/cab_prepare.cpp
  src/games/cab_rows.cpp
  src/games/cab_link_pages.cpp
  src/games/cab_sound_test.cpp
  src/games/cab_module.cpp
  src/games/cab_race.cpp
  src/games/cab_link.cpp
  src/games/cab_headless.cpp
  src/games/scud/course_select.cpp
  src/net/link.cpp
  src/net/lobby.cpp
  ${ROMSETS_C}
  ${VERSION_CPP})
add_dependencies(cab603_game version_cpp shaders)
target_link_libraries(cab603_game PUBLIC core603_ui)
target_include_directories(cab603_game PRIVATE ${CMAKE_SOURCE_DIR}/src)   # version.cpp: src/version.h
if(WIN32)
  target_link_libraries(cab603_game PUBLIC ws2_32)
endif()
target_compile_options(cab603_game PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

add_executable(cab603_headless src/headless_main.cpp ${WIN_RC})
target_link_libraries(cab603_headless core603_headless cab603_game)

# ---- Cab603's own tests (tests/cab603_tests.cpp, no game needed; `ctest --test-dir build`, CI
# on every push; TECHNICAL 18); the core's (build/core603_tests) come with it (CORE603_TESTS)
option(CAB603_TESTS "Build cab603_tests" ON)
if(CAB603_TESTS AND NOT ANDROID)
  add_executable(cab603_tests tests/cab603_tests.cpp ${WIN_RC})
  target_link_libraries(cab603_tests cab603_game)
  target_include_directories(cab603_tests PRIVATE ${CMAKE_SOURCE_DIR}/src ${CORE_DIR}/tests)
  target_compile_options(cab603_tests PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
  add_test(NAME cab603_tests COMMAND cab603_tests)
endif()

# ---- the game program
if(D2_HEADLESS_ONLY)
  return()
endif()
# the window: core603_app (app::run, SDL) around cab::Module
set(CAB603_SRCS src/main.cpp)
if(ANDROID)
  # the app (android/, core/tools/build_android.sh --app): SDL's Java activity loads libmain.so
  # and calls SDL_main (SDL_main.h renames our main); SDL is static inside it
  add_library(cab603 SHARED ${CAB603_SRCS})
  set_target_properties(cab603 PROPERTIES OUTPUT_NAME main)
  add_dependencies(cab603 hook_impl main_hook)   # libadrenotools' hooks, put in the APK beside it
else()
  add_executable(cab603 ${CAB603_SRCS} ${WIN_RC})
endif()
if(WIN32)
  set_target_properties(cab603 PROPERTIES WIN32_EXECUTABLE ON)   # no console window behind the game
endif()
target_link_libraries(cab603 core603_app cab603_game)   # SDL through core603_app
target_include_directories(cab603 PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_options(cab603 PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
if(D2_FETCH_SDL AND NOT ANDROID)
  target_link_options(cab603 PRIVATE -static-libstdc++ -static-libgcc)
endif()

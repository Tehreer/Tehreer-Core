cmake_minimum_required(VERSION 3.16)

# ------------------------------------------------------------------------------
# Dependencies
# ------------------------------------------------------------------------------

set(SDL_SHARED OFF CACHE BOOL "Build SDL as a static library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL as a static library" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Skip the SDL test library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Skip the SDL tests" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "Skip installing SDL" FORCE)

FetchContent_Declare(
  SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.4.22
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL3)

# ------------------------------------------------------------------------------
# Demo Application
# ------------------------------------------------------------------------------

add_executable(TehreerDemo
  Source/Assets.c
  Source/Assets.h
  Source/Canvas.c
  Source/Canvas.h
  Source/Drawing.c
  Source/Drawing.h
  Source/Label.c
  Source/Label.h
  Source/LabelScreen.c
  Source/LabelScreen.h
  Source/Screen.h
  Source/main.c
)
set_target_properties(TehreerDemo PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)
target_compile_definitions(TehreerDemo PRIVATE DEMO_FONTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Fonts")
target_link_libraries(TehreerDemo PRIVATE Tehreer::Tehreer SDL3::SDL3)
add_sanitizers(TehreerDemo)

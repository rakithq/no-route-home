# SDL3 and Rakit UI. Rakit UI is a fixed release: CMake checks the SHA-256 of
# its archive. SYSTEM: the warnings of the game do not apply to its headers.
include(FetchContent)

# 3.4 is the first version with SDL_SavePNG.
find_package(SDL3 3.4 REQUIRED CONFIG COMPONENTS SDL3)

# RAKIT_UI_BUILD_SAMPLES also adds the SDL3 GPU backend, which the game needs.
# EXCLUDE_FROM_ALL keeps the samples themselves out of the build.
set(RAKIT_UI_BUILD_SAMPLES ON)
FetchContent_Declare(rakit_ui
    URL https://github.com/rakithq/rakit-ui/archive/refs/tags/v0.5.0.tar.gz
    URL_HASH SHA256=ba0948d7d98d9d361cd7aeda041c15c6c2a14b47f16c0b849479cac74f6b0542
    EXCLUDE_FROM_ALL SYSTEM)
FetchContent_MakeAvailable(rakit_ui)

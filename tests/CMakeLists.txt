# core/ is split into role folders; tests that compile core sources directly (rather than
# linking sdlgf::core) need every one of them on the include path for bare-name includes.
set(SDLGF_CORE_INCLUDES
    "${CMAKE_SOURCE_DIR}/core"
    "${CMAKE_SOURCE_DIR}/core/audio"
    "${CMAKE_SOURCE_DIR}/core/graphics"
    "${CMAKE_SOURCE_DIR}/core/input"
    "${CMAKE_SOURCE_DIR}/core/platform"
    "${CMAKE_SOURCE_DIR}/core/scene"
    "${CMAKE_SOURCE_DIR}/core/util"
)

# --- Platform layer (time, UTF conversion, executable path) ---------------------------
add_executable(sdlgf_platform_test
    platform_test.cpp
    "${CMAKE_SOURCE_DIR}/core/platform/Platform.cpp"
)
target_include_directories(sdlgf_platform_test PRIVATE ${SDLGF_CORE_INCLUDES})
target_link_libraries(sdlgf_platform_test PRIVATE SDL3::SDL3)   # Platform uses SDL's message box
add_test(NAME platform COMMAND sdlgf_platform_test)

# Compile-only: verifies the non-Windows type stand-ins have Win32-compatible layout.
add_library(sdlgf_portable_types_check OBJECT portable_types_check.cpp)
target_include_directories(sdlgf_portable_types_check PRIVATE ${SDLGF_CORE_INCLUDES})
add_dependencies(sdlgf_platform_test sdlgf_portable_types_check)

# --- Key translation (DIK <-> SDL scancode) -----------------------------------------
add_executable(sdlgf_keys_test
    keys_test.cpp
    "${CMAKE_SOURCE_DIR}/core/input/Keys.cpp"
)
target_include_directories(sdlgf_keys_test PRIVATE ${SDLGF_CORE_INCLUDES})
target_link_libraries(sdlgf_keys_test PRIVATE SDL3::SDL3)
add_test(NAME keys COMMAND sdlgf_keys_test)

# --- Math types (Vec/Mat/Colour); with -DSDLGF_D3DX_CROSSCHECK=ON also compared against the real D3DX9 --
add_executable(sdlgf_math_test math_test.cpp)
target_include_directories(sdlgf_math_test PRIVATE ${SDLGF_CORE_INCLUDES})
if(WIN32 AND SDLGF_D3DX_CROSSCHECK)
    target_compile_definitions(sdlgf_math_test PRIVATE SDLGF_HAVE_D3DX)
    target_link_libraries(sdlgf_math_test PRIVATE sdlgf_d3dx9)
    add_custom_command(TARGET sdlgf_math_test POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SDLGF_D3DX9_RUNTIME_DLL}" "$<TARGET_FILE_DIR:sdlgf_math_test>"
        VERBATIM)
endif()
add_test(NAME math COMMAND sdlgf_math_test)

# --- Easing / tween / shake helpers (header only) ---------------------------------------------------
add_executable(sdlgf_tween_test tween_test.cpp)
target_include_directories(sdlgf_tween_test PRIVATE ${SDLGF_CORE_INCLUDES})
add_test(NAME tween COMMAND sdlgf_tween_test)

# --- Boss fight rules (header only, lives in demo/enemies) -----------------------------------------
add_executable(sdlgf_boss_mechanics_test boss_mechanics_test.cpp)
target_include_directories(sdlgf_boss_mechanics_test PRIVATE "${CMAKE_SOURCE_DIR}/demo/enemies")
add_test(NAME boss_mechanics COMMAND sdlgf_boss_mechanics_test)

# --- Text layout/rasterisation (SDL_ttf), checked against the golden images and GDI measurements ----
add_executable(sdlgf_text_test
    text_test.cpp
    "${CMAKE_SOURCE_DIR}/core/graphics/Text.cpp"
    "${CMAKE_SOURCE_DIR}/core/platform/Platform.cpp"
)
target_include_directories(sdlgf_text_test PRIVATE ${SDLGF_CORE_INCLUDES} "${CMAKE_CURRENT_SOURCE_DIR}/golden")
target_compile_definitions(sdlgf_text_test PRIVATE
    SDLGF_ASSET_DIR="${CMAKE_SOURCE_DIR}/demo"
    SDLGF_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
target_link_libraries(sdlgf_text_test PRIVATE SDL3_ttf::SDL3_ttf SDL3::SDL3)
add_test(NAME text COMMAND sdlgf_text_test)

# --- Renderer: golden scenes drawn with the SDL renderer (software driver, headless) and compared
#     with the images the old Direct3D 9 renderer produced ----------------------------------------
add_executable(sdlgf_render_test render_test.cpp)
target_include_directories(sdlgf_render_test PRIVATE "${CMAKE_SOURCE_DIR}/core/Extras" "${CMAKE_CURRENT_SOURCE_DIR}/golden")
target_compile_definitions(sdlgf_render_test PRIVATE
    SDLGF_ASSET_DIR="${CMAKE_SOURCE_DIR}/demo"
    SDLGF_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/golden")
target_link_libraries(sdlgf_render_test PRIVATE sdlgf::core)
add_test(NAME render COMMAND sdlgf_render_test "${CMAKE_BINARY_DIR}/render_test_out")

# --- Asset pool + async loader, headless ------------------------------------------------------------
add_executable(sdlgf_assets_test assets_test.cpp)
target_compile_definitions(sdlgf_assets_test PRIVATE SDLGF_ASSET_DIR="${CMAKE_SOURCE_DIR}/demo")
target_link_libraries(sdlgf_assets_test PRIVATE sdlgf::core)
add_test(NAME assets COMMAND sdlgf_assets_test)

# --- Post-processing effects, headless (software renderer) -----------------------------------------
add_executable(sdlgf_postprocess_test postprocess_test.cpp)
target_link_libraries(sdlgf_postprocess_test PRIVATE sdlgf::core)
add_test(NAME postprocess COMMAND sdlgf_postprocess_test)

# --- Audio: WAV/OGG decoding, software mixer, AudioManager on SDL's dummy audio driver --------------
add_executable(sdlgf_audio_test audio_test.cpp)
target_compile_definitions(sdlgf_audio_test PRIVATE SDLGF_AUDIO_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/audio")
target_link_libraries(sdlgf_audio_test PRIVATE sdlgf::core)
add_test(NAME audio COMMAND sdlgf_audio_test)

# --- Application window + InputManager, headless (SDL "dummy" video driver) ---------
add_executable(sdlgf_input_test input_test.cpp)
target_link_libraries(sdlgf_input_test PRIVATE sdlgf::core)
add_test(NAME input COMMAND sdlgf_input_test)

# --- Static checks --------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    # Include/asset path case + backslashes
    add_test(NAME portability_lint
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/check_portability.py")
    # Every DIK -> SDL scancode row agrees with SDL's own Windows scancode table
    set(_sdl_win_scancodes "${sdl3_SOURCE_DIR}/src/events/scancodes_windows.h")
    if(EXISTS "${_sdl_win_scancodes}")
        add_test(NAME key_table
                 COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/verify_key_table.py" "${_sdl_win_scancodes}")
    endif()
endif()

if(WIN32)
    # Keys.h must agree with the real <dinput.h>: a differing value is a macro
    # redefinition (C4005), which this target turns into an error.
    add_library(sdlgf_dik_values_check OBJECT dik_values_check.cpp)
    target_include_directories(sdlgf_dik_values_check PRIVATE ${SDLGF_CORE_INCLUDES})
    target_compile_options(sdlgf_dik_values_check PRIVATE /we4005)
    add_dependencies(sdlgf_keys_test sdlgf_dik_values_check)
endif()

cmake_minimum_required(VERSION 3.20)
project(ContractsEnhanced VERSION 0.5.1 LANGUAGES CXX)

if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Contracts Enhanced requires the MSVC Win32 (x86) toolchain")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/W4 /permissive- /utf-8)

add_library(contracts_fixes STATIC src/fixes/registry.cpp src/fixes/framelimit.cpp src/fixes/aspect.cpp
            src/fixes/menuscale.cpp src/fixes/settings.cpp src/fixes/timer.cpp src/fixes/twosided.cpp
            src/fixes/glow.cpp src/fixes/scroll.cpp src/fixes/menulight.cpp src/fixes/smoke.cpp
            src/fixes/textures.cpp src/fixes/splash.cpp src/fixes/indoorrain.cpp src/fixes/shadows.cpp
            src/fixes/reticle.cpp
            src/common/code_patch.cpp src/common/game_ini.cpp src/common/timer_patch.cpp
            src/common/game_build.cpp src/common/capture_format.cpp)
target_compile_definitions(contracts_fixes PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(contracts_fixes PUBLIC user32 gdi32 bcrypt)

add_library(contracts_proxy SHARED src/proxy/d3d8_proxy.cpp src/proxy/frame_capture.cpp src/proxy/d3d8.def)
set_target_properties(contracts_proxy PROPERTIES OUTPUT_NAME d3d8)
target_compile_definitions(contracts_proxy PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(contracts_proxy PRIVATE contracts_fixes)

enable_testing()
add_executable(fixes_test tests/native/fixes_test.cpp)
target_link_libraries(fixes_test PRIVATE contracts_fixes)
add_test(NAME fixes_test COMMAND fixes_test)

add_executable(settings_test tests/native/settings_test.cpp)
target_compile_definitions(settings_test PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(settings_test PRIVATE contracts_fixes)
add_test(NAME settings_test COMMAND settings_test)

add_executable(timer_test tests/native/timer_test.cpp)
target_link_libraries(timer_test PRIVATE contracts_fixes)
add_test(NAME timer_test COMMAND timer_test)
set_tests_properties(timer_test PROPERTIES TIMEOUT 15)

add_executable(capture_test tests/native/capture_test.cpp)
target_link_libraries(capture_test PRIVATE contracts_fixes)
add_test(NAME capture_test COMMAND capture_test)

add_executable(shadows_test tests/native/shadows_test.cpp)
target_link_libraries(shadows_test PRIVATE contracts_fixes)
# It draws on a real Direct3D 8 device, so the release workflow treats it like the other _smoke tests.
add_test(NAME shadows_smoke COMMAND shadows_test)
set_tests_properties(shadows_smoke PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

add_executable(proxy_smoke tests/native/proxy_smoke.cpp)
target_link_libraries(proxy_smoke PRIVATE user32)
add_dependencies(proxy_smoke contracts_proxy)
add_test(NAME proxy_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/active active)
add_test(NAME passthrough_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/passthrough passthrough)
add_test(NAME capture_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/capture capture)
add_test(NAME twosided_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/twosided twosided)
add_test(NAME onesided_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/onesided onesided)
add_test(NAME glow_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/glow glow)
add_test(NAME scroll_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/scroll scroll)
add_test(NAME textures_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/textures textures)
add_test(NAME reticle_smoke COMMAND proxy_smoke $<TARGET_FILE:contracts_proxy>
         ${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>/reticle reticle)
set_tests_properties(proxy_smoke passthrough_smoke capture_smoke twosided_smoke onesided_smoke glow_smoke scroll_smoke
                     textures_smoke reticle_smoke PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

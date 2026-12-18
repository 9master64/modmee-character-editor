cmake_minimum_required(VERSION 3.20)
project(modmee CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(VISE_SDK "" CACHE PATH "VISE SDK include dir")

# The VISE plugin: a small loader that runs the core from a copy and reloads it when it changes.
add_library(modmee MODULE src/loader.cpp)
set_target_properties(modmee PROPERTIES PREFIX "" SUFFIX ".asi")

# The mod itself: the editor (LOOK_ONLY leaves out parts that are not in this package).
add_library(modmee_core MODULE src/gtafits_net.cpp src/plugin.cpp src/thumbcap.cpp)
set_target_properties(modmee_core PROPERTIES PREFIX "" SUFFIX ".dll")
target_compile_definitions(modmee_core PRIVATE LOOK_ONLY MODMEE_ANATOMY)
option(MODMEE_SLIDER_DIAGNOSTICS "Enable the developer body slider measurement tool" OFF)
if(MODMEE_SLIDER_DIAGNOSTICS)
  target_compile_definitions(modmee_core PRIVATE MODMEE_SLIDER_DIAGNOSTICS)
endif()

# One independent runtime per installed character. The importer installs a
# numbered copy only when its model and texture pack have been verified.
set(CHARACTER_SDK "${VISE_SDK}" CACHE PATH "VISE SDK with hook support (ABI 1.6)")
add_library(character MODULE src/plugin.cpp src/thumbcap.cpp)
set_target_properties(character PROPERTIES PREFIX "" SUFFIX ".bin")
target_include_directories(character BEFORE PRIVATE ${CHARACTER_SDK})
target_compile_definitions(character PRIVATE LOOK_ONLY MODMEE_CHARACTER)

foreach(t modmee modmee_core character)
  target_include_directories(${t} PRIVATE ${VISE_SDK} src)
  target_compile_options(${t} PRIVATE /W3 /EHa /utf-8 /bigobj)
  target_compile_definitions(${t} PRIVATE _CRT_SECURE_NO_WARNINGS)
  set_property(TARGET ${t} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endforeach()

# Garment Studio's hidden converter (F5 -> Clothes -> Custom clothing). Game independent, no SDK, no third-party code.
# Installed beside the core as plugins/modmee_core/modmee_garment.exe; F5 starts it without a window.
add_executable(modmee_garment src/garment_studio/helper_main.cpp)
target_include_directories(modmee_garment PRIVATE src)
target_compile_options(modmee_garment PRIVATE /W3 /EHsc /utf-8 /bigobj)
target_compile_definitions(modmee_garment PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
set_property(TARGET modmee_garment PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")

option(MODMEE_PANEL_TEST "Build the standalone offscreen panel smoke test" OFF)
if(MODMEE_PANEL_TEST)
  add_executable(gtafits_test ../tests/gtafits_net.cpp src/gtafits_net.cpp)
  target_include_directories(gtafits_test PRIVATE src)
  add_executable(panel_test src/gtafits_net.cpp ../tests/panel_windows.cpp src/thumbcap.cpp)
  target_include_directories(panel_test PRIVATE ${VISE_SDK} src)
  target_compile_options(panel_test PRIVATE /W3 /EHa /utf-8 /bigobj)
  target_compile_definitions(panel_test PRIVATE GTAFITS_OFFLINE _CRT_SECURE_NO_WARNINGS LOOK_ONLY MODMEE_ANATOMY)
  set_property(TARGET panel_test PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")

  add_executable(file_contracts ../tests/file_contracts.cpp)
  target_include_directories(file_contracts PRIVATE src)
  target_compile_definitions(file_contracts PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
  target_compile_options(file_contracts PRIVATE /W3 /utf-8)
  add_executable(vise_test ../tests/vise_windows.cpp)
  set(VISE_TEST_SDK "${CHARACTER_SDK}" CACHE PATH "Host SDK for the registration test (1.6 or newer)")
  target_include_directories(vise_test PRIVATE ${VISE_TEST_SDK} src)
  target_compile_definitions(vise_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(vise_test PRIVATE /W3 /utf-8)
  set_property(TARGET vise_test PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
  add_dependencies(vise_test modmee modmee_core character)
endif()

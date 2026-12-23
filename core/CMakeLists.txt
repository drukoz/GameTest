cmake_minimum_required(VERSION 3.24)

project(ddr_core VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
enable_testing()

function(ddr_apply_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /WX)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror)
  endif()
endfunction()

FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)
set(JSON_SystemInclude ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(
  doctest
  URL https://codeload.github.com/doctest/doctest/tar.gz/v2.4.11
  URL_HASH SHA256=632ed2c05a7f53fa961381497bf8069093f0d6628c5f26286161fbd32a560186
)
FetchContent_Populate(doctest)
add_library(doctest INTERFACE)
add_library(doctest::doctest ALIAS doctest)
target_include_directories(doctest INTERFACE SYSTEM $<BUILD_INTERFACE:${doctest_SOURCE_DIR}>)
target_compile_features(doctest INTERFACE cxx_std_20)

FetchContent_Declare(
  dr_libs
  URL https://codeload.github.com/mackron/dr_libs/tar.gz/dfbebc36e7a17a0f9511798c1bd77d96f0e74413
  URL_HASH SHA256=3b985f8c14fd34718ba209f8df265f49bdbd0800e51b6fec559e4ecfd98d2261
)
FetchContent_Populate(dr_libs)

FetchContent_Declare(
  stb
  URL https://codeload.github.com/nothings/stb/tar.gz/21866938dc8288aec83f31bb02e655a0d3847cd7
  URL_HASH SHA256=53acae7521c3456309e5ca44a738819040e2c458b1a8e808d2950abbea5e146c
)
FetchContent_Populate(stb)

add_library(ddr_thirdparty_audio INTERFACE)
target_include_directories(
  ddr_thirdparty_audio
  INTERFACE SYSTEM $<BUILD_INTERFACE:${dr_libs_SOURCE_DIR}> $<BUILD_INTERFACE:${stb_SOURCE_DIR}>
)

add_library(
  ddr_core STATIC
  src/timing.cpp
  src/chart_json.cpp
  src/judge.cpp
  src/audio_decode.cpp
  src/tempo.cpp
  src/autochart.cpp
)
target_include_directories(
  ddr_core PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>
)
target_compile_features(ddr_core PUBLIC cxx_std_20)
target_link_libraries(ddr_core PUBLIC nlohmann_json::nlohmann_json ddr_thirdparty_audio)
ddr_apply_warnings(ddr_core)

function(ddr_add_test name source)
  add_executable(${name} ${source})
  target_compile_features(${name} PRIVATE cxx_std_20)
  target_link_libraries(${name} PRIVATE ddr_core doctest::doctest)
  ddr_apply_warnings(${name})
  add_test(NAME ${name} COMMAND ${name})
endfunction()

ddr_add_test(test_timing tests/test_timing.cpp)
ddr_add_test(test_chart_json tests/test_chart_json.cpp)
ddr_add_test(test_judge tests/test_judge.cpp)
ddr_add_test(test_audio tests/test_audio.cpp)
ddr_add_test(test_tempo tests/test_tempo.cpp)
ddr_add_test(test_autochart tests/test_autochart.cpp)

cmake_minimum_required(VERSION 3.20)
project(Blockast LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(Blockast WIN32 src/main.cpp)
add_executable(BlockastGame WIN32 src/game_main.cpp)

foreach(target Blockast BlockastGame)
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
endforeach()

if(WIN32)
  enable_language(RC)
  configure_file(src/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/Blockast.rc @ONLY)
  target_sources(Blockast PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/Blockast.rc)
  target_sources(BlockastGame PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/Blockast.rc)
endif()

target_link_libraries(Blockast PRIVATE user32 gdi32 comdlg32 winmm xinput9_1_0)
target_link_libraries(BlockastGame PRIVATE user32 gdi32 winmm xinput9_1_0)

if(MSVC)
  foreach(target Blockast BlockastGame)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /EHsc)
  endforeach()
endif()

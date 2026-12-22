cmake_minimum_required(VERSION 3.14)

project("mc")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_FLAGS_DEBUG "-g -O1")
set(CMAKE_CXX_FLAGS_RELEASE "-O3")
set(CMAKE_CXX_FLAGS "-Wall -Wpedantic -Werror")

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()


find_package(X11 REQUIRED)
find_package(Vulkan REQUIRED)

add_library(mc_lib
  src/mc/minecraft.cpp
  src/mc/window.cpp
  src/mc/vulkan.cpp
)

target_include_directories(mc_lib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(mc_lib PUBLIC X11::X11 Vulkan::Vulkan)

add_executable(mc
  src/main.cpp
)

target_link_libraries(mc mc_lib)

add_custom_target(copy_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        ${CMAKE_BINARY_DIR}/assets
    COMMENT "Copying assets"
)
add_dependencies(mc copy_assets)

include(FetchContent)

FetchContent_Declare(
  json
  GIT_REPOSITORY https://github.com/Boxur/JSON
  GIT_TAG main
)
FetchContent_MakeAvailable(json)

target_link_libraries(mc json)

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/f840327b0f76408eafde2440af3b2f0a70662ea6.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googletest)

enable_testing()

include(GoogleTest)

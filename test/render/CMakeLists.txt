# ESP32 App Foundation (c) 2026 CB Labs
#
# https://github.com/cblabs-org/esp32-app-foundation
#
# SPDX-License-Identifier: Apache-2.0
#
# Module: test/render/CMakeLists.txt
# Description: Standalone host render harness verifying pixel-level rendering of
#              all 8 contracted U8G2GL system/diagnostics screens plus
#              U8G2GLFaultScreen using real U8g2 2.36.18 and real
#              cblabs-org/u8g2gl#runtime-v1.0.0.
#
# Usage:
#   cmake -S test/render -B tmp/render-build \
#         -DU8G2_SOURCE_DIR="$PWD/.pio/libdeps/native/U8g2" \
#         -DU8G2GL_SOURCE_DIR=/path/to/u8g2gl
#   cmake --build tmp/render-build --target verify_all

cmake_minimum_required(VERSION 3.20)
project(u8g2gl_render_harness LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- Pinned upstream versions ------------------------------------------------
set(U8G2_PINNED_VERSION "2.36.18")
set(U8G2GL_PINNED_SHA "runtime-v1.0.0")
set(HARNESS_BUILD_VERSION "0.0.12-harness")

get_filename_component(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(RENDER_OUTPUT_DIR "${REPO_ROOT}/tmp/render-out" CACHE PATH "Where rendered PBM files are written")

# --- U8g2 source (supports upstream git layout & PlatformIO Arduino layout) --
set(U8G2_SOURCE_DIR "" CACHE PATH "Existing U8g2 checkout (skips FetchContent)")
if(U8G2_SOURCE_DIR)
  set(U8G2_DIR "${U8G2_SOURCE_DIR}")
else()
  include(FetchContent)
  FetchContent_Declare(u8g2
    GIT_REPOSITORY https://github.com/olikraus/u8g2.git
    GIT_TAG        ${U8G2_PINNED_VERSION}
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  no_cmake_project_here)
  FetchContent_MakeAvailable(u8g2)
  set(U8G2_DIR "${u8g2_SOURCE_DIR}")
endif()

if(EXISTS "${U8G2_DIR}/csrc/u8g2.h")
  set(U8G2_LAYOUT "upstream (csrc/ + cppsrc/)")
  set(U8G2_CLIB_DIR "${U8G2_DIR}/csrc")
  set(U8G2_CPP_DIR  "${U8G2_DIR}/cppsrc")
elseif(EXISTS "${U8G2_DIR}/src/clib/u8g2.h")
  set(U8G2_LAYOUT "arduino/platformio (src/clib/ + src/)")
  set(U8G2_CLIB_DIR "${U8G2_DIR}/src/clib")
  set(U8G2_CPP_DIR  "${U8G2_DIR}/src")
else()
  message(FATAL_ERROR
    "U8G2_SOURCE_DIR '${U8G2_DIR}' matches neither csrc/u8g2.h nor src/clib/u8g2.h")
endif()

if(EXISTS "${U8G2_DIR}/.git")
  execute_process(COMMAND git -C "${U8G2_DIR}" describe --tags --exact-match
                  OUTPUT_VARIABLE U8G2_DESCRIBE
                  OUTPUT_STRIP_TRAILING_WHITESPACE
                  ERROR_QUIET)
  if(U8G2_DESCRIBE)
    set(U8G2_SOURCE_DESCRIPTION "${U8G2_LAYOUT}, git tag ${U8G2_DESCRIBE}")
    if(NOT U8G2_DESCRIBE STREQUAL U8G2_PINNED_VERSION)
      message(WARNING "U8G2_SOURCE_DIR is at tag '${U8G2_DESCRIBE}', expected ${U8G2_PINNED_VERSION}")
    endif()
  else()
    set(U8G2_SOURCE_DESCRIPTION "${U8G2_LAYOUT}, git checkout")
  endif()
else()
  set(U8G2_SOURCE_DESCRIPTION "${U8G2_LAYOUT}, non-git dir")
endif()

file(GLOB U8G2_C_SOURCES "${U8G2_CLIB_DIR}/*.c")
list(SORT U8G2_C_SOURCES)
set(U8G2_CPP_SOURCES "${U8G2_CPP_DIR}/U8g2lib.cpp")
if(EXISTS "${U8G2_CPP_DIR}/U8x8lib.cpp")
  list(APPEND U8G2_CPP_SOURCES "${U8G2_CPP_DIR}/U8x8lib.cpp")
endif()

add_library(u8g2_real STATIC ${U8G2_C_SOURCES} ${U8G2_CPP_SOURCES})
target_include_directories(u8g2_real SYSTEM PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/shim
  ${U8G2_CPP_DIR}
  ${U8G2_CLIB_DIR})
target_compile_definitions(u8g2_real PUBLIC
  ARDUINO=10819
  U8G2_WITHOUT_FONT_ROTATION
  U8G2_WITHOUT_UNICODE
  U8X8_NO_HW_SPI
  U8X8_NO_HW_I2C)

# --- U8G2GL runtime (no forced -include u8g2gl_generated_config.h!) ---------
set(U8G2GL_SOURCE_DIR "" CACHE PATH "Existing U8G2GL checkout (skips FetchContent)")
if(U8G2GL_SOURCE_DIR)
  if(NOT EXISTS "${U8G2GL_SOURCE_DIR}/src/core/u8g2gl_core.h")
    message(FATAL_ERROR "U8G2GL_SOURCE_DIR '${U8G2GL_SOURCE_DIR}' has no src/core/u8g2gl_core.h")
  endif()
  set(U8G2GL_DIR "${U8G2GL_SOURCE_DIR}")
  set(U8G2GL_SOURCE_DESCRIPTION "override U8G2GL_SOURCE_DIR (expected runtime compat with ${U8G2GL_PINNED_SHA})")
else()
  include(FetchContent)
  FetchContent_Declare(u8g2gl
    GIT_REPOSITORY https://github.com/cblabs-org/u8g2gl.git
    GIT_TAG        ${U8G2GL_PINNED_SHA}
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES ""
    SOURCE_SUBDIR  no_cmake_project_here)
  FetchContent_MakeAvailable(u8g2gl)
  set(U8G2GL_DIR "${u8g2gl_SOURCE_DIR}")
  set(U8G2GL_SOURCE_DESCRIPTION "FetchContent https://github.com/cblabs-org/u8g2gl.git sha ${U8G2GL_PINNED_SHA}")
endif()

file(GLOB_RECURSE U8G2GL_RUNTIME_SOURCES "${U8G2GL_DIR}/src/*.cpp")
list(FILTER U8G2GL_RUNTIME_SOURCES EXCLUDE REGEX "/src/editor/")
list(SORT U8G2GL_RUNTIME_SOURCES)

add_library(u8g2gl_runtime STATIC ${U8G2GL_RUNTIME_SOURCES})
target_include_directories(u8g2gl_runtime PUBLIC "${U8G2GL_DIR}/src")
target_link_libraries(u8g2gl_runtime PUBLIC u8g2_real)

# --- Generated UI (committed generated/, compiled unmodified) ----------------
set(U8G2GL_UI_DIR "${REPO_ROOT}/uidesign/ssd1322-256x64/u8g2gl/generated")
file(GLOB U8G2GL_UI_SOURCES "${U8G2GL_UI_DIR}/*.cpp")
list(SORT U8G2GL_UI_SOURCES)

add_library(u8g2gl_ui STATIC ${U8G2GL_UI_SOURCES})
target_include_directories(u8g2gl_ui PUBLIC "${U8G2GL_UI_DIR}")
target_link_libraries(u8g2gl_ui PUBLIC u8g2gl_runtime)

# --- U8G2GLDisplay screen controllers + carousel + screensaver ---------------
set(U8G2GL_MODULE_DIR "${REPO_ROOT}/modules/U8G2GLDisplay")
add_library(u8g2gl_screens STATIC
  ${U8G2GL_MODULE_DIR}/U8G2GLCarouselEngine.cpp
  ${U8G2GL_MODULE_DIR}/U8G2GLScreensaverController.cpp
  ${U8G2GL_MODULE_DIR}/screens/SystemScreens.cpp
  ${U8G2GL_MODULE_DIR}/screens/DiagnosticsScreen.cpp
  ${U8G2GL_MODULE_DIR}/screens/U8G2GLFaultScreen.cpp)
target_include_directories(u8g2gl_screens PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/shim
  ${U8G2GL_MODULE_DIR}
  ${REPO_ROOT}/include)
target_compile_definitions(u8g2gl_screens PUBLIC
  BUILD_VERSION=harnessBuildVersion\(\))
target_link_libraries(u8g2gl_screens PUBLIC u8g2gl_ui)
target_compile_options(u8g2gl_screens PRIVATE -Wall -Wextra)

# --- Render harness executable -----------------------------------------------
add_executable(render_harness
  main.cpp
  shim/HostEnvironment.cpp)
target_link_libraries(render_harness PRIVATE u8g2gl_screens)
target_compile_definitions(render_harness PRIVATE
  U8G2_PINNED_VERSION="${U8G2_PINNED_VERSION}"
  U8G2_SOURCE_DESCRIPTION="${U8G2_SOURCE_DESCRIPTION}"
  U8G2GL_PINNED_SHA="${U8G2GL_PINNED_SHA}"
  U8G2GL_SOURCE_DESCRIPTION="${U8G2GL_SOURCE_DESCRIPTION}"
  HARNESS_DEFAULT_BUILD_VERSION="${HARNESS_BUILD_VERSION}")
target_compile_options(render_harness PRIVATE -Wall -Wextra)

# --- One-command verification target -----------------------------------------
add_custom_target(verify_all
  COMMAND render_harness --out "${RENDER_OUTPUT_DIR}"
  DEPENDS render_harness
  COMMENT "Rendering and verifying all U8G2GL screens into ${RENDER_OUTPUT_DIR}"
  VERBATIM)

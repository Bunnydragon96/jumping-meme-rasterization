cmake_minimum_required(VERSION 3.16)
project(Brinco VERSION 1.0.0 LANGUAGES C CXX
        DESCRIPTION "Animacion 3D por rasterizacion en CPU - COMP 4046")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A software rasterizer is unusable without optimizations: default to Release.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Windows: link the C/C++ runtime statically (/MT) so brinco.exe runs on any
# Windows 11 PC without installing the Visual C++ Redistributable.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(BRINCO_BUILD_WINDOW "Compila la ventana interactiva (requiere SDL2)" ON)
option(BRINCO_FETCH_SDL "Descarga y compila SDL2 si no esta instalado" ON)

# ---------------------------------------------------------------- core library
# Everything except the window: math, rasterizer, scene and animation.
add_library(brinco_core STATIC
  src/core/thread_pool.cpp
  src/core/profiler.cpp
  src/core/assets.cpp
  src/render/mesh.cpp
  src/render/obj_io.cpp
  src/render/rasterizer.cpp
  src/render/particle_renderer.cpp
  src/render/hud.cpp
  src/render/image_io.cpp
  src/anim/timeline.cpp
  src/scene/particles.cpp
  src/scene/model_library.cpp
  src/scene/character.cpp
  src/scene/world.cpp
  src/scene/scene.cpp
  src/app/engine.cpp
  src/app/headless.cpp
)
target_include_directories(brinco_core PUBLIC src)
# Last-resort location of the .obj models: the source tree it was built from.
target_compile_definitions(brinco_core PRIVATE BRINCO_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets")

find_package(Threads REQUIRED)
target_link_libraries(brinco_core PUBLIC Threads::Threads)

if(MSVC)
  target_compile_options(brinco_core PUBLIC /W4 /permissive- /utf-8)
  target_compile_definitions(brinco_core PUBLIC _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  target_compile_options(brinco_core PUBLIC -Wall -Wextra)
endif()

# ------------------------------------------------------------------ executable
add_executable(brinco src/main.cpp)
target_link_libraries(brinco PRIVATE brinco_core)

# The models are data files: copy them next to the executable so the build
# folder (or brinco.exe on Windows) can be moved and still finds them.
add_custom_command(TARGET brinco POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:brinco>/assets
  COMMENT "Copiando assets/ (modelos .obj) junto al ejecutable")

include(GNUInstallDirs)
install(TARGETS brinco RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY assets/ DESTINATION ${CMAKE_INSTALL_DATADIR}/brinco/assets)

# -------------------------------------------------------------- modeling tool
# Writes the .obj files of assets/models. Only needed to change a model; the
# animation itself never runs this code.
add_executable(brinco_modelgen EXCLUDE_FROM_ALL tools/modelgen/modelgen.cpp tools/modelgen/primitives.cpp)
target_include_directories(brinco_modelgen PRIVATE tools/modelgen)
target_link_libraries(brinco_modelgen PRIVATE brinco_core)

if(BRINCO_BUILD_WINDOW)
  # 1) Use an installed SDL2 (Homebrew, vcpkg, system package) when available.
  find_package(SDL2 CONFIG QUIET)
  if(NOT SDL2_FOUND AND BRINCO_FETCH_SDL)
    # 2) Otherwise download the official source release and build it statically,
    #    so the result is a single executable with no DLL to copy.
    include(FetchContent)
    message(STATUS "SDL2 no encontrado: se descargara y compilara (solo la primera vez)")
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
    set(SDL_FORCE_STATIC_VCRT ON CACHE BOOL "" FORCE)  # same /MT runtime as Brinco
    FetchContent_Declare(SDL2
      URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.8/SDL2-2.32.8.tar.gz
    )
    FetchContent_MakeAvailable(SDL2)
  endif()

  if(TARGET SDL2::SDL2-static)
    set(BRINCO_SDL_TARGET SDL2::SDL2-static)
  elseif(TARGET SDL2::SDL2)
    set(BRINCO_SDL_TARGET SDL2::SDL2)
  else()
    message(FATAL_ERROR
      "No se encontro SDL2. Instale SDL2, active BRINCO_FETCH_SDL=ON, "
      "o compile sin ventana con -DBRINCO_BUILD_WINDOW=OFF.")
  endif()

  target_sources(brinco PRIVATE src/app/window_app.cpp)
  target_link_libraries(brinco PRIVATE ${BRINCO_SDL_TARGET})
  target_compile_definitions(brinco PRIVATE BRINCO_HAS_WINDOW=1)
endif()

message(STATUS "Brinco: ventana=${BRINCO_BUILD_WINDOW}, tipo de compilacion=${CMAKE_BUILD_TYPE}")

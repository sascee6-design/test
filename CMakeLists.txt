cmake_minimum_required(VERSION 3.20)

project(empty LANGUAGES C)

# --- C11 без расширений: строгий переносимый код ---------------------------
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Тип сборки" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

# --- жёсткий гейт тулчейна: только LLVM (clang + lld) ----------------------
option(EMPTY_REQUIRE_LLVM "Требовать clang + ld.lld (пресет llvm)" OFF)

if(EMPTY_REQUIRE_LLVM)
  if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR
      "Нужен clang (LLVM), а найден ${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER}")
  endif()
  # Гарантируем lld на уровне линковки, не полагаясь на переменные кеша.
  add_link_options(-fuse-ld=lld)
  message(STATUS "LLVM-тулчейн: clang ${CMAKE_C_COMPILER_VERSION} + ld.lld (принудительно)")
endif()

# --- зависимости ----------------------------------------------------------
find_path(SDL2_INCLUDE_DIR NAMES SDL.h PATH_SUFFIXES SDL2 REQUIRED)
find_library(SDL2_LIBRARY NAMES SDL2 REQUIRED)
find_package(ZLIB REQUIRED)

message(STATUS "SDL2 headers: ${SDL2_INCLUDE_DIR}")
message(STATUS "SDL2 library: ${SDL2_LIBRARY}")
message(STATUS "zlib:         ${ZLIB_VERSION_STRING}")

# --- ядро: растеризатор, геометрия, шрифт, PNG ----------------------------
add_library(empty_core STATIC
  src/theme.c
  src/layout.c
  src/font.c
  src/raster.c
  src/png.c
)
target_include_directories(empty_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(empty_core PUBLIC ZLIB::ZLIB)

# --- игра -----------------------------------------------------------------
add_executable(empty src/main.c)
target_include_directories(empty PRIVATE ${SDL2_INCLUDE_DIR})
target_link_libraries(empty PRIVATE empty_core ${SDL2_LIBRARY})

# SDL2 бывает статической: тогда нужны её системные спутники.
if(UNIX)
  find_package(Threads REQUIRED)
  target_link_libraries(empty PRIVATE m ${CMAKE_DL_LIBS} Threads::Threads)
endif()

# --- независимая проверка скриншота (читает PNG, а не память процесса) ----
add_executable(verify tools/verify.c)
target_link_libraries(verify PRIVATE empty_core)

install(TARGETS empty RUNTIME DESTINATION bin)

message(STATUS "C compiler:   ${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}")

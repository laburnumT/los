add_subdirectory(vfs)
add_subdirectory(romfs)

add_library(
  fs
  STATIC
  dir.c
  file.c
)

target_link_libraries(
  fs
  PUBLIC
  vfs
  romfs
  PRIVATE
  kernel_headers
  lib_headers
  libelfk
  gcc
)

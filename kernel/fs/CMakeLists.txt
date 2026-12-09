add_subdirectory(vfs)
add_subdirectory(romfs)
add_subdirectory(ext2)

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
  ext2
  PRIVATE
  kernel_headers
  lib_headers
  libelfk
  gcc
)

add_library(
  ext2
  ext2.c
)

target_link_libraries(
  ext2
  PRIVATE
  kernel_headers
  lib_headers
  gcc
)

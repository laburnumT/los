cmake_minimum_required(VERSION 3.20)

set(CMAKE_TRY_COMPILE_TARGET_TYPE "STATIC_LIBRARY")

set(ROOTFS_DIR "${CMAKE_BINARY_DIR}/rootfs")

set(ROMFS_IMG "${CMAKE_BINARY_DIR}/root.romfs")
find_program(
  GENROMFS
  genromfs
  REQUIRED
)

set(EXT2_IMG "${CMAKE_BINARY_DIR}/root.ext2")
set(EXT2_SIZE_MB 32)
find_program(
  GENEXT2
  mkfs.ext2
  REQUIRED
)

file(
  MAKE_DIRECTORY
  ${ROOTFS_DIR}
)

add_custom_target(
  initrd
  BYPRODUCTS ${ROMFS_IMG}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${ROOTFS_DIR}
  COMMAND ${GENROMFS} -d ${ROOTFS_DIR} -f ${ROMFS_IMG}
  VERBATIM
)

add_custom_command(
  OUTPUT ${EXT2_IMG}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${ROOTFS_DIR}
  COMMAND dd if=/dev/zero of=${EXT2_IMG} bs=1M count=${EXT2_SIZE_MB} status=none
  COMMAND mkfs.ext2 -F -b 1024 -d ${ROOTFS_DIR} -O ^large_file ${EXT2_IMG}
  DEPENDS lsh cat ls dog rm mkdir rmdir
  VERBATIM
)

add_custom_target(
  ext2_img
  DEPENDS ${EXT2_IMG}
)

if("${CMAKE_BUILD_TYPE}" STREQUAL "OPTIMISED")
  add_compile_options(-O2)
else()
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
  add_compile_options(-Og)
  add_compile_options(-fsanitize=undefined)
  set(LOS_UBSAN_ENABLED ON)
endif()

project(
  los
  LANGUAGES C ASM
)

add_compile_options(
  -std=gnu23
  -fms-extensions
  -ggdb3
  -Wall
  -Wextra
  -masm=intel
  -Wno-comment
  -ffreestanding
  -isystem=/usr/include
)

add_subdirectory(lib)
add_subdirectory(bin)
add_subdirectory(kernel)

target_link_libraries(
  los.kernel
  PRIVATE
  lib_headers
)

add_custom_target(
  copy_scripts
  ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
  ${CMAKE_CURRENT_SOURCE_DIR}/scripts
  ${CMAKE_CURRENT_BINARY_DIR}/scripts
)

add_dependencies(
  los.kernel
  initrd
  ext2_img
)

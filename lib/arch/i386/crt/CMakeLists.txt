add_library(
  los_crtn
  OBJECT
  crtn.s
)

add_library(
  los_crt0
  OBJECT
  crt0.s
)

add_library(
  los_crti
  OBJECT
  crti.s
)

set(
  LOS_USER_LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker.ld"
  CACHE FILEPATH "" FORCE
)

function(add_los_user_program target_name)
  set(options ROOTFS)
  set(oneValueArgs OUTPUT_NAME ROOTFS_SUBDIR)
  set(multiValueArgs SOURCES INCLUDES LIBRARIES LINK_OPTIONS)
  cmake_parse_arguments(ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

  add_executable(
    ${target_name}
    ${ARG_SOURCES}
  )

  if(ARG_INCLUDES)
    target_include_directories(
      ${target_name}
      PRIVATE
      ${ARG_INCLUDES}
    )
  endif()

  target_link_libraries(
    ${target_name}
    PRIVATE
    $<TARGET_OBJECTS:los_crti>
    ${CRTBEGIN_O}
    lib_headers
    libc
    gcc
    ${ARG_LIBRARIES}
    ${CRTEND_O}
    $<TARGET_OBJECTS:los_crtn>
    $<TARGET_OBJECTS:los_crt0>
  )

  target_link_options(
    ${target_name}
    PRIVATE
    -pie
    -nostdlib
    -static
    ${ARG_LINK_OPTIONS}
  )

  set_target_properties(
    ${target_name}
    PROPERTIES
    OUTPUT_NAME
    ${target_name}
  )

  if(ARG_ROOTFS)
    add_custom_command(
      TARGET ${target_name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory ${ROOTFS_DIR}/bin
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:${target_name}>"
        "${ROOTFS_DIR}/bin/${target_name}"
      VERBATIM
    )

    add_dependencies(initrd ${target_name})
  endif()
endfunction()

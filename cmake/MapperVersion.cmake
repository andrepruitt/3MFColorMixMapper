# Resolve the numeric package version and the more descriptive About text.
# An explicit version keeps release jobs and manual CI package names consistent.
function(mapper_version)
  set(version "0.0.0")
  set(display "0.0.0 (unversioned)")
  if(DEFINED MAPPER_RELEASE_VERSION)
    if(NOT MAPPER_RELEASE_VERSION MATCHES "^[0-9]+[.][0-9]+([.][0-9]+)?$")
      message(FATAL_ERROR "Expected a numeric release version such as 1.2 or 1.2.3")
    endif()
    set(version "${MAPPER_RELEASE_VERSION}")
    set(display "${version}")
  elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    find_package(Git QUIET)
    if(GIT_FOUND)
      # Track worktree HEAD separately from the shared branch and tag database.
      # CONFIGURE_DEPENDS also detects a tag added without a new commit.
      foreach(ref HEAD packed-refs refs/heads refs/tags)
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --git-path "${ref}"
          WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" OUTPUT_VARIABLE path
          OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(path)
          get_filename_component(path "${path}" ABSOLUTE)
          if(ref MATCHES "^refs/")
            file(GLOB_RECURSE files CONFIGURE_DEPENDS "${path}/*")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${files})
          elseif(EXISTS "${path}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
          endif()
        endif()
      endforeach()

      # Accept annotated and lightweight release tags. Exclude prerelease labels.
      execute_process(COMMAND "${GIT_EXECUTABLE}" describe --tags --long
        --match "v[0-9]*.[0-9]*" --exclude "v*[!0-9.]*" --exclude "v*.*.*.*"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" OUTPUT_VARIABLE tag
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
      if(tag MATCHES "^v([0-9]+[.][0-9]+([.][0-9]+)?)-([0-9]+)-(g[0-9a-f]+)$")
        set(version "${CMAKE_MATCH_1}")
        set(display "${version}")
        if(NOT CMAKE_MATCH_3 STREQUAL "0")
          set(display "${version}-${CMAKE_MATCH_3}-${CMAKE_MATCH_4}")
        endif()
      endif()
    endif()
  endif()
  set(MAPPER_VERSION_DEFAULT "${version}" PARENT_SCOPE)
  set(MAPPER_ABOUT_VERSION "${display}" PARENT_SCOPE)
  message(STATUS "3MFColorMixMapper About version: ${display}")
endfunction()

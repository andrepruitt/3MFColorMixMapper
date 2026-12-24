# TARGET_FILE_DIR may be the version directory inside QtCore.framework.
# macdeployqt needs the directory containing the sibling frameworks.
function(mapper_qt_library_dir core_dir output)
  string(REGEX REPLACE "/QtCore[.]framework(/.*)?$" "" _lib "${core_dir}")
  set(${output} "${_lib}" PARENT_SCOPE)
endfunction()

# CMake scans each MODULE as an independent Mach-O root. BUNDLE_EXECUTABLE
# expands @executable_path but does not give a plug-in the app's LC_RPATHs.
# Inspect only staged files, before the final deep signature.
function(mapper_check_qt_rpath binary frameworks)
  execute_process(COMMAND otool -l "${binary}" OUTPUT_VARIABLE _commands
    COMMAND_ERROR_IS_FATAL ANY)
  string(REGEX MATCHALL "name @rpath/Qt[A-Za-z0-9_]+[.]framework/[^ \n\r\t]+"
    _imports "${_commands}")
  if(NOT _imports)
    return()
  endif()

  foreach(_import IN LISTS _imports)
    string(REPLACE "name @rpath/" "" _relative "${_import}")
    if(NOT EXISTS "${frameworks}/${_relative}")
      message(FATAL_ERROR "Missing deployed framework ${frameworks}/${_relative} required by "
        "${binary}. Check the Qt SDK and macdeployqt paths printed above.")
    endif()
  endforeach()

  set(_runpath "@executable_path/../Frameworks")
  if(_commands MATCHES "path @executable_path/[.][.]/Frameworks/? +[(]offset ")
    return()
  endif()
  message(STATUS "Adding ${_runpath} to staged binary ${binary}")
  execute_process(COMMAND install_name_tool -add_rpath "${_runpath}" "${binary}"
    COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# CPack supplies the temporary install prefix. Run the same generated install
# rules directly because the normal Makefile preinstall step would rebuild ALL
# and recursively invoke this packaging target.
string(TOUPPER "${CPACK_BUILD_CONFIG}" _config)
if(NOT _config STREQUAL "RELEASE")
  return()
endif()
set(CMAKE_INSTALL_MESSAGE NEVER)
set(CMAKE_INSTALL_CONFIG_NAME "${CPACK_BUILD_CONFIG}")
include("${CPACK_INDX_BUILD_DIR}/cmake_install.cmake")

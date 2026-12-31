# Store-only configuration. No keys, private certificates or passwords belong
# in the CMake cache. The packaging tool reads signing inputs at invocation.
enable_language(OBJCXX)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
set(MAPPER_BUILD_NUMBER "" CACHE STRING "Optional positive App Store build number")
set(_store_dir "${CMAKE_CURRENT_SOURCE_DIR}/store")
target_sources(MapperWidgets PRIVATE src/StoreAccess.mm inc/StoreAccess.hpp)
set_property(TARGET MapperWidgets PROPERTY OBJCXX_STANDARD ${CMAKE_CXX_STANDARD})
set_source_files_properties(src/StoreAccess.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_compile_definitions(MapperWidgets PUBLIC MAPPER_STORE=1)
target_link_libraries(MapperWidgets PRIVATE "-framework AppKit" "-framework Foundation")

# Preserve resource names because the picker groups models by image path.
set(_resources "${CMAKE_CURRENT_SOURCE_DIR}/resources")
file(STRINGS "${_resources}/Targets.qrc" _images REGEX "<file>targets/.*[.]png</file>")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_resources}/Targets.qrc")
set(_xml "<RCC><qresource prefix=\"/\">\n")
foreach(_line IN LISTS _images)
  string(REGEX REPLACE ".*<file>([^<]+)</file>.*" "\\1" _alias "${_line}")
  string(APPEND _xml "<file alias=\"${_alias}\">${_store_dir}/Printer.xpm</file>\n")
endforeach()
string(APPEND _xml "<file alias=\"targets/profiles.json\">${_resources}/targets/profiles.json</file>\n</qresource></RCC>")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/StoreTargets.qrc" CONTENT "${_xml}" @ONLY)

#------------------------------------------------------------------------------
# @brief Add an explicit, local-only distribution target.
# @details The installer runs in an isolated staging directory. Packaging never
#          uploads the result. The release workflow continues to use CPack.
# @param None.
# @return None.
#------------------------------------------------------------------------------
function(mapper_store_package)
  set(_dest "${PROJECT_NAME}.app/Contents/Resources")
  install(FILES "${_store_dir}/PrivacyInfo.xcprivacy"
                "${CMAKE_CURRENT_SOURCE_DIR}/docs/store/privacy.html"
                "${CMAKE_CURRENT_SOURCE_DIR}/docs/store/Review.3mf" DESTINATION "${_dest}")
  install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/prusa_fdm_mixer/LICENSE"
          DESTINATION "${_dest}/licenses" RENAME prusa-fdm-mixer.txt)
  add_custom_target(AppStorePackage
    COMMAND "${Python3_EXECUTABLE}" "${_store_dir}/package.py" build
      --cmake "${CMAKE_COMMAND}" --build-dir "${CMAKE_BINARY_DIR}"
      --config "$<CONFIG>" --number "${MAPPER_BUILD_NUMBER}"
      --version "${PROJECT_VERSION}" --notices "${INDX_NOTICES_DIR}"
    DEPENDS ${PROJECT_NAME} VERBATIM USES_TERMINAL)
endfunction()

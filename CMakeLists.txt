cmake_minimum_required(VERSION 3.16)
# Tagged builds use the same version for About, bundle metadata and CPack.
set(MAPPER_VERSION_DEFAULT "1.2")
if(DEFINED MAPPER_RELEASE_VERSION)
  if(NOT MAPPER_RELEASE_VERSION MATCHES "^[0-9]+[.][0-9]+([.][0-9]+)?$")
    message(FATAL_ERROR "Expected a numeric release version such as 1.2 or 1.2.3")
  endif()
  set(MAPPER_VERSION_DEFAULT "${MAPPER_RELEASE_VERSION}")
endif()
project(3MFColorMixMapper VERSION ${MAPPER_VERSION_DEFAULT} LANGUAGES CXX)
# CPU rasterization needs optimization. Respect explicit build types and Xcode.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
find_package(QT NAMES Qt5 Qt6 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Xml Network)

# Qt 6.8.3's FindWrapOpenGL adds AGL even when the macOS SDK omits it.
# Qt Gui propagates that entry to the application and every test executable.
# Drop only the obsolete framework, keeping OpenGL and all other dependencies.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND TARGET WrapOpenGL::WrapOpenGL)
  get_target_property(_mapper_gl_links WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_mapper_gl_links)
    set(_mapper_gl_filtered "${_mapper_gl_links}")
    list(FILTER _mapper_gl_filtered EXCLUDE REGEX "^(-framework +AGL|.*/AGL[.]framework(/.*)?)$")
    if(NOT "${_mapper_gl_filtered}" STREQUAL "${_mapper_gl_links}")
      set_property(TARGET WrapOpenGL::WrapOpenGL PROPERTY INTERFACE_LINK_LIBRARIES "${_mapper_gl_filtered}")
      message(STATUS "Removed obsolete AGL framework from Qt's macOS link dependencies")
    endif()
  endif()
  unset(_mapper_gl_filtered)
  unset(_mapper_gl_links)
endif()

if(QT_VERSION_MAJOR EQUAL 6)
  set(CMAKE_CXX_STANDARD 17)
endif()
# Support a versioned Homebrew keg or another nonstandard installation.
set(LIBZIP_ROOT "" CACHE PATH "Installation prefix containing include/zip.h and lib/libzip")
set(_zip_prefixes "${LIBZIP_ROOT}" "$ENV{LIBZIP_ROOT}")
if(APPLE)
  find_program(_brew brew HINTS /opt/homebrew/bin /usr/local/bin)
  if(_brew)
    execute_process(COMMAND "${_brew}" --prefix libzip
      OUTPUT_VARIABLE _brew_zip OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    list(APPEND _zip_prefixes "${_brew_zip}")
  endif()
  list(APPEND _zip_prefixes /opt/homebrew/opt/libzip /usr/local/opt/libzip
       /opt/homebrew /usr/local /opt/local)
endif()
if(LIBZIP_ROOT)
  list(PREPEND CMAKE_PREFIX_PATH "${LIBZIP_ROOT}")
endif()
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(ZIP QUIET IMPORTED_TARGET libzip)
endif()
if(TARGET PkgConfig::ZIP)
  set(ZIP_TARGET PkgConfig::ZIP)
  message(STATUS "Using libzip from pkg-config")
else()
  find_package(libzip CONFIG QUIET HINTS ${_zip_prefixes})
  if(TARGET libzip::zip)
    set(ZIP_TARGET libzip::zip)
    message(STATUS "Using libzip package at ${libzip_DIR}")
  else()
    # Some distributions install the library and headers without CMake metadata.
    find_path(LIBZIP_INCLUDE_DIR NAMES zip.h HINTS ${_zip_prefixes} PATH_SUFFIXES include)
    find_library(LIBZIP_LIBRARY NAMES zip libzip HINTS ${_zip_prefixes} PATH_SUFFIXES lib lib64)
    find_path(LIBZIP_CONFIG_INCLUDE_DIR NAMES zipconf.h
      HINTS "${LIBZIP_INCLUDE_DIR}" ${_zip_prefixes} PATH_SUFFIXES include lib/libzip/include)
    if(NOT LIBZIP_INCLUDE_DIR OR NOT LIBZIP_CONFIG_INCLUDE_DIR OR NOT LIBZIP_LIBRARY)
      message(FATAL_ERROR "Missing libzip headers or library. On macOS run brew install libzip "
        "and pass -DLIBZIP_ROOT=<libzip installation prefix> when configuring.")
    endif()
    add_library(MapperZip UNKNOWN IMPORTED)
    set_target_properties(MapperZip PROPERTIES IMPORTED_LOCATION "${LIBZIP_LIBRARY}"
      INTERFACE_INCLUDE_DIRECTORIES "${LIBZIP_INCLUDE_DIR};${LIBZIP_CONFIG_INCLUDE_DIR}")
    set(ZIP_TARGET MapperZip)
    message(STATUS "Using libzip library ${LIBZIP_LIBRARY} and headers ${LIBZIP_INCLUDE_DIR}")
  endif()
endif()
add_library(Mapper STATIC
  src/Optics.cpp src/Filament.cpp src/PrinterProfile.cpp src/PartIndex.cpp
  src/PaintCodec.cpp src/PrinterProfiles.cpp src/PrinterTarget.cpp src/BedPlacement.cpp src/ProfileTransfer.cpp
  src/StudioModel.cpp src/StudioExport.cpp src/Validation.cpp src/ColorMatch.cpp
  src/ObjSize.cpp src/ObjImport.cpp src/StudioImport.cpp src/Project.cpp src/ColorMix.cpp src/Scene.cpp
  third_party/prusa_fdm_mixer/prusa_fdm_mixer.cpp)
target_include_directories(Mapper PUBLIC inc PRIVATE third_party/prusa_fdm_mixer)
target_link_libraries(Mapper PUBLIC Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Xml ${ZIP_TARGET})
option(INDX_ENABLE_OPENGL "Use desktop OpenGL via EGL for Linux previews" ON)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND INDX_ENABLE_OPENGL)
  find_package(OpenGL QUIET COMPONENTS OpenGL EGL)
  find_path(INDX_GLCORE_INCLUDE_DIR GL/glcorearb.h)
  if(TARGET OpenGL::OpenGL AND TARGET OpenGL::EGL AND INDX_GLCORE_INCLUDE_DIR)
    add_library(MapperOpenGL STATIC src/OpenGLPreview.cpp inc/OpenGLPreview.hpp)
  target_include_directories(MapperOpenGL PRIVATE inc)
    set_target_properties(MapperOpenGL PROPERTIES AUTOMOC OFF)
    target_compile_definitions(MapperOpenGL PUBLIC INDX_OPENGL=1)
    target_include_directories(MapperOpenGL PRIVATE "${INDX_GLCORE_INCLUDE_DIR}")
    target_link_libraries(MapperOpenGL PUBLIC Qt${QT_VERSION_MAJOR}::Gui
                          PRIVATE OpenGL::OpenGL OpenGL::EGL)
    message(STATUS "Linux OpenGL preview enabled")
  else()
    message(WARNING "OpenGL or EGL development files missing. Using CPU previews.")
  endif()
endif()

option(INDX_ENABLE_D3D11 "Use Direct3D 11 for Windows previews" ON)
if(WIN32 AND INDX_ENABLE_D3D11)
  add_library(MapperD3D11 STATIC src/D3D11Preview.cpp inc/D3D11Preview.hpp)
  target_include_directories(MapperD3D11 PRIVATE inc)
  set_target_properties(MapperD3D11 PROPERTIES AUTOMOC OFF)
  target_compile_definitions(MapperD3D11 PUBLIC INDX_D3D11=1)
  target_link_libraries(MapperD3D11 PUBLIC Qt${QT_VERSION_MAJOR}::Gui PRIVATE d3d11 d3dcompiler)
endif()

option(INDX_ENABLE_METAL "Use Metal to rasterize macOS previews" ON)
if(APPLE AND INDX_ENABLE_METAL)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD ${CMAKE_CXX_STANDARD})
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  find_library(INDX_METAL_FRAMEWORK Metal)
  find_library(INDX_FOUNDATION_FRAMEWORK Foundation)
  if(NOT INDX_METAL_FRAMEWORK OR NOT INDX_FOUNDATION_FRAMEWORK)
    message(FATAL_ERROR "Metal and Foundation required. For CPU only use -DINDX_ENABLE_METAL=OFF")
  endif()
  add_library(MapperMetal STATIC src/MetalPreview.mm inc/MetalPreview.hpp)
  target_include_directories(MapperMetal PRIVATE inc)
  set_target_properties(MapperMetal PROPERTIES AUTOMOC OFF)
  target_compile_options(MapperMetal PRIVATE -fobjc-arc)
  target_compile_definitions(MapperMetal PUBLIC INDX_METAL=1)
  target_link_libraries(MapperMetal PUBLIC Qt${QT_VERSION_MAJOR}::Gui
                        PRIVATE "${INDX_METAL_FRAMEWORK}" "${INDX_FOUNDATION_FRAMEWORK}")
endif()

# Compile the production widgets once for the desktop app and the test drivers.
add_library(MapperWidgets STATIC
  src/ObjSizeDialog.cpp src/SpoolButton.cpp src/SourceButton.cpp src/Destination.cpp src/ColorRow.cpp
  src/ComparisonHistory.cpp src/Comparison.cpp src/LayerPreview.cpp inc/Comparison.hpp src/PlatePicker.cpp
  src/FilamentDialog.cpp src/ModeChoices.cpp src/Workflow.cpp src/MainWindow.cpp inc/MainWindow.hpp src/ProjectWorker.cpp inc/ProjectWorker.hpp
  src/Preferences.cpp src/ToolSlot.cpp src/ColorSetup.cpp src/MixDialog.cpp src/PrinterButton.cpp
  src/PrinterIcons.cpp src/Studio.cpp src/TargetPicker.cpp
  src/MainWindowProfiles.cpp src/MainWindowPrinter.cpp src/MainWindowControls.cpp
  src/MainWindowMapping.cpp src/MainWindowFiles.cpp src/MainWindowLoading.cpp)
target_compile_definitions(MapperWidgets PUBLIC
  MAPPER_APP_NAME="${PROJECT_NAME}" MAPPER_VERSION="${PROJECT_VERSION}")
target_link_libraries(MapperWidgets PUBLIC Mapper Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network)
foreach(backend MapperMetal MapperD3D11 MapperOpenGL)
  if(TARGET ${backend})
    target_link_libraries(MapperWidgets PUBLIC ${backend})
  endif()
endforeach()

set(MAPPER_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/resources/Studio.qrc"
                     "${CMAKE_CURRENT_SOURCE_DIR}/resources/Targets.qrc")
add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE src/Main.cpp ${MAPPER_RESOURCES})
set_target_properties(${PROJECT_NAME} PROPERTIES AUTORCC ON
  MACOSX_BUNDLE_BUNDLE_NAME "${PROJECT_NAME}"
  MACOSX_BUNDLE_GUI_IDENTIFIER "com.saltcitysoftware.3MFColorMixMapper"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE MapperWidgets)
include(cmake/Icons.cmake)
# Keep development builds available on toolchains without portable deployment.
get_target_property(_qt_type Qt${QT_VERSION_MAJOR}::Core TYPE)
set(_portable_default OFF)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24 AND NOT CMAKE_CROSSCOMPILING
    AND NOT _qt_type STREQUAL "STATIC_LIBRARY"
    AND (WIN32 OR APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
  set(_portable_default ON)
endif()
option(INDX_PORTABLE "Bundle dependencies and package Release builds" ${_portable_default})
if(INDX_PORTABLE)
  include(cmake/Portable.cmake)
else()
  install(TARGETS ${PROJECT_NAME} BUNDLE DESTINATION . RUNTIME DESTINATION bin)
endif()
include(CTest)
if(BUILD_TESTING)
  add_subdirectory(test)
endif()

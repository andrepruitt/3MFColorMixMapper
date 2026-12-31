# UNCLASSIFIED
# Copyright (c) 2026 Salt City Software
#------------------------------------------------------------------------------
# @file CMakeLists.txt
# @brief Build 3MFColorMixMapper, its preview backends and its tests.
# @date 2026-12-27
#
# @details Mapper handles file conversion and color calculations.
#          MapperWidgets adds the desktop workflow and preview rendering.
#          The application and tests link the same production libraries.
#          Sections 9 and 10 cover packaging and local verification.
#
# @param MAPPER_RELEASE_VERSION Optional numeric release override.
# @param LIBZIP_ROOT Optional installation prefix for libzip.
# @param INDX_ENABLE_OPENGL Enable the Linux OpenGL backend.
# @param INDX_ENABLE_D3D11 Enable the Windows Direct3D backend.
# @param INDX_ENABLE_METAL Enable the macOS Metal backend.
# @param INDX_PORTABLE Bundle dependencies for distribution.
# @param BUILD_TESTING Register test executables with CTest.
# @return No file-level return value. CMake generates the selected build system.
#------------------------------------------------------------------------------

#------------------------------------------------------------------------------
# 1. Project identity and version
#------------------------------------------------------------------------------
# The base build supports CMake 3.16. Section 9 checks the additional
# requirements for portable packages.
#
# Resolve the version before project() creates PROJECT_VERSION. The release
# workflow supplies MAPPER_RELEASE_VERSION. Local builds normally use Git
# tags. MAPPER_ABOUT_VERSION can include a commit count and hash while the
# bundle and package version stays numeric.
cmake_minimum_required(VERSION 3.16)
# Keep the Store build opt-in. Never sign, change resources or request
# sandbox privileges in the existing GitHub release configuration.
option(INDX_APP_STORE "Build a sandboxed Mac App Store variant" OFF)
include(cmake/MapperVersion.cmake)
mapper_version()
project(3MFColorMixMapper VERSION ${MAPPER_VERSION_DEFAULT} LANGUAGES CXX)

#------------------------------------------------------------------------------
# 2. Compiler defaults and Qt code generation
#------------------------------------------------------------------------------
# Makefiles and single-config Ninja select a configuration at configure
# time. Xcode, Visual Studio and multi-config Ninja select one at build
# time with --config. An explicit Debug build takes precedence.
# CPU rasterization needs optimization. Respect explicit build types and Xcode.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Start with standard C++11 for Qt 5. Section 3 raises this to C++17 for
# Qt 6 before creating any targets. Require the chosen language level
# and disable compiler-specific extensions.
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt's meta-object compiler generates signal, slot and property support
# for Q_OBJECT classes. Targets inherit this setting when created.
set(CMAKE_AUTOMOC ON)

#------------------------------------------------------------------------------
# 3. Qt discovery and macOS framework compatibility
#------------------------------------------------------------------------------
# The first lookup selects a Qt installation. The second requests all
# required modules from that major version. A Qt 6 build therefore uses
# Qt6::Widgets, Qt6::Xml and Qt6::Network consistently.
find_package(QT NAMES Qt5 Qt6 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Xml Network)

# Qt 6.8.3's FindWrapOpenGL adds AGL even when the macOS SDK omits it.
# Qt Gui propagates that entry to the application and every test executable.
# Drop only the obsolete framework, keeping OpenGL and all other dependencies.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND TARGET WrapOpenGL::WrapOpenGL)
  # Read the transitive link list from Qt's wrapper target. Fixing it
  # here covers the desktop executable and every test that links Qt Gui.
  get_target_property(_mapper_gl_links WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_mapper_gl_links)
    set(_mapper_gl_filtered "${_mapper_gl_links}")
    # Match both the linker flag and absolute framework paths. Preserve
    # the order of the remaining entries and skip unnecessary updates.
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

#------------------------------------------------------------------------------
# 4. Find libzip and expose a single dependency to Mapper
#------------------------------------------------------------------------------
# A 3MF project is a ZIP archive. Each discovery path below produces one
# ZIP_TARGET carrying the library and its include directories. Check the
# configure log to see which path succeeded if several copies are installed.
# Support a versioned Homebrew keg or another nonstandard installation.
set(LIBZIP_ROOT "" CACHE PATH "Installation prefix containing include/zip.h and lib/libzip")
set(_zip_prefixes "${LIBZIP_ROOT}" "$ENV{LIBZIP_ROOT}")
if(APPLE)
  # Ask the active Homebrew installation for its libzip prefix. Also
  # check common Apple Silicon, Intel and MacPorts locations.
  find_program(_brew brew HINTS /opt/homebrew/bin /usr/local/bin)
  if(_brew)
    execute_process(COMMAND "${_brew}" --prefix libzip
      OUTPUT_VARIABLE _brew_zip OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    list(APPEND _zip_prefixes "${_brew_zip}")
  endif()
  list(APPEND _zip_prefixes /opt/homebrew/opt/libzip /usr/local/opt/libzip
       /opt/homebrew /usr/local /opt/local)
endif()

# Pass -DLIBZIP_ROOT=/path/to/prefix to add a search prefix. The cache
# and environment hints above also feed the direct searches below.
if(LIBZIP_ROOT)
  list(PREPEND CMAKE_PREFIX_PATH "${LIBZIP_ROOT}")
endif()

# Try pkg-config first. Its imported target supplies the include paths
# and link flags recorded in libzip.pc. A missing tool or module is fine
# because the next two paths can work without pkg-config.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(ZIP QUIET IMPORTED_TARGET libzip)
endif()
if(TARGET PkgConfig::ZIP)
  set(ZIP_TARGET PkgConfig::ZIP)
  message(STATUS "Using libzip from pkg-config")
else()
  # Next try libzip's own CMake package. Check for the exported target
  # that the rest of this build can actually link.
  find_package(libzip CONFIG QUIET HINTS ${_zip_prefixes})
  if(TARGET libzip::zip)
    set(ZIP_TARGET libzip::zip)
    message(STATUS "Using libzip package at ${libzip_DIR}")
  else()
    # Some distributions install the library and headers without CMake metadata.
    find_path(LIBZIP_INCLUDE_DIR NAMES zip.h HINTS ${_zip_prefixes} PATH_SUFFIXES include)
    find_library(LIBZIP_LIBRARY NAMES zip libzip HINTS ${_zip_prefixes} PATH_SUFFIXES lib lib64)
    # zip.h includes the generated zipconf.h. Some installations keep
    # the latter in an architecture-specific directory under lib/.
    find_path(LIBZIP_CONFIG_INCLUDE_DIR NAMES zipconf.h
      HINTS "${LIBZIP_INCLUDE_DIR}" ${_zip_prefixes} PATH_SUFFIXES include lib/libzip/include)
    if(NOT LIBZIP_INCLUDE_DIR OR NOT LIBZIP_CONFIG_INCLUDE_DIR OR NOT LIBZIP_LIBRARY)
      message(FATAL_ERROR "Missing libzip headers or library. On macOS run brew install libzip "
        "and pass -DLIBZIP_ROOT=<libzip installation prefix> when configuring.")
    endif()
    # Describe the existing binary as an imported target. UNKNOWN lets
    # CMake link a library without guessing its type from its filename.
    # Both header locations travel with the target to its consumers.
    add_library(MapperZip UNKNOWN IMPORTED)
    set_target_properties(MapperZip PROPERTIES IMPORTED_LOCATION "${LIBZIP_LIBRARY}"
      INTERFACE_INCLUDE_DIRECTORIES "${LIBZIP_INCLUDE_DIR};${LIBZIP_CONFIG_INCLUDE_DIR}")
    set(ZIP_TARGET MapperZip)
    message(STATUS "Using libzip library ${LIBZIP_LIBRARY} and headers ${LIBZIP_INCLUDE_DIR}")
  endif()
endif()

#------------------------------------------------------------------------------
# 5. Mapper core library
#------------------------------------------------------------------------------
# Add parsing, geometry, validation and color algorithms here. Keeping
# the core independent of Qt Widgets lets conversion tests run without
# a main window. The final source supplies the bundled Prusa mixer.
add_library(Mapper STATIC
  src/Optics.cpp src/Filament.cpp src/PrinterProfile.cpp src/PartIndex.cpp
  src/PaintCodec.cpp src/PrinterProfiles.cpp src/PrinterTarget.cpp src/BedPlacement.cpp src/ProfileTransfer.cpp
  src/StudioModel.cpp src/StudioExport.cpp src/Validation.cpp src/ColorMatch.cpp
  src/ObjSize.cpp src/ObjImport.cpp src/StudioImport.cpp src/Project.cpp src/ColorMix.cpp src/Scene.cpp
  third_party/prusa_fdm_mixer/prusa_fdm_mixer.cpp)

# PUBLIC requirements apply to Mapper and propagate to targets linking it.
# Consumers include headers from inc/. Only Mapper needs direct access to
# the third-party mixer headers, so that directory stays PRIVATE.
target_include_directories(Mapper PUBLIC inc PRIVATE third_party/prusa_fdm_mixer)
target_link_libraries(Mapper PUBLIC Qt${QT_VERSION_MAJOR}::Gui Qt${QT_VERSION_MAJOR}::Xml ${ZIP_TARGET})

#------------------------------------------------------------------------------
# 6. Platform-specific preview libraries
#------------------------------------------------------------------------------
# The CPU rasterizer in Comparison.cpp remains available in every build.
# Each optional library exports a compile definition that enables its code
# path in the shared preview. Section 7 links only targets created here.
# Disable the matching INDX_ENABLE_* option for a CPU-only build.
#
# Linux uses desktop OpenGL for drawing and EGL for context creation.
# Check the GL core declarations as well as both imported link targets.
# Missing development files leave the CPU path available.
option(INDX_ENABLE_OPENGL "Use desktop OpenGL via EGL for Linux previews" ON)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND INDX_ENABLE_OPENGL)
  find_package(OpenGL QUIET COMPONENTS OpenGL EGL)
  find_path(INDX_GLCORE_INCLUDE_DIR GL/glcorearb.h)
  if(TARGET OpenGL::OpenGL AND TARGET OpenGL::EGL AND INDX_GLCORE_INCLUDE_DIR)
    add_library(MapperOpenGL STATIC src/OpenGLPreview.cpp inc/OpenGLPreview.hpp)
  target_include_directories(MapperOpenGL PRIVATE inc)
    # These backend classes need no Qt meta-object generation. All three
    # backends expose Qt GUI types and keep native graphics APIs private.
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

# Windows obtains the Direct3D runtime interface and shader compiler
# from the Windows SDK. Other platforms skip this target.
option(INDX_ENABLE_D3D11 "Use Direct3D 11 for Windows previews" ON)
if(WIN32 AND INDX_ENABLE_D3D11)
  add_library(MapperD3D11 STATIC src/D3D11Preview.cpp inc/D3D11Preview.hpp)
  target_include_directories(MapperD3D11 PRIVATE inc)
  set_target_properties(MapperD3D11 PROPERTIES AUTOMOC OFF)
  target_compile_definitions(MapperD3D11 PUBLIC INDX_D3D11=1)
  target_link_libraries(MapperD3D11 PUBLIC Qt${QT_VERSION_MAJOR}::Gui PRIVATE d3d11 d3dcompiler)
endif()

# Only Metal needs Objective-C++. Enable it here so other platforms can
# configure with a C++ compiler alone. Match the selected C++ language
# level and apply automatic reference counting only to Metal code.
option(INDX_ENABLE_METAL "Use Metal to rasterize macOS previews" ON)
if(APPLE AND INDX_ENABLE_METAL)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD ${CMAKE_CXX_STANDARD})
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  find_library(INDX_METAL_FRAMEWORK Metal)
  find_library(INDX_FOUNDATION_FRAMEWORK Foundation)
  # An enabled Metal build needs both frameworks. Report the CPU-only
  # alternative during configuration if an SDK component is missing.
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

#------------------------------------------------------------------------------
# 7. Shared desktop interface and renderer selection
#------------------------------------------------------------------------------
# Add dialogs, controls and preview behavior here. List headers containing
# Q_OBJECT alongside their sources so AUTOMOC finds them even when the
# headers live in inc/ and the implementations live in src/.
# Compile the production widgets once for the desktop app and the test drivers.
add_library(MapperWidgets STATIC
  src/ObjSizeDialog.cpp src/SpoolButton.cpp src/SourceButton.cpp src/Destination.cpp src/ColorRow.cpp
  src/ComparisonHistory.cpp src/Comparison.cpp src/LayerPreview.cpp inc/Comparison.hpp src/PlatePicker.cpp
  src/FilamentDialog.cpp src/ModeChoices.cpp src/Workflow.cpp src/MainWindow.cpp inc/MainWindow.hpp src/ProjectWorker.cpp inc/ProjectWorker.hpp
  src/Preferences.cpp src/ToolSlot.cpp src/ColorSetup.cpp src/MixDialog.cpp src/PrinterButton.cpp
  src/PrinterIcons.cpp src/Studio.cpp src/TargetPicker.cpp
  src/MainWindowProfiles.cpp src/MainWindowPrinter.cpp src/MainWindowControls.cpp
  src/MainWindowMapping.cpp src/MainWindowFiles.cpp src/MainWindowLoading.cpp)

# Main.cpp receives these definitions in the application and WindowTests.
# The About dialog reads the version stored on QApplication, so changing
# the version helper updates the dialog without editing UI strings.
target_compile_definitions(MapperWidgets PUBLIC
  MAPPER_APP_NAME="${PROJECT_NAME}" MAPPER_VERSION="${MAPPER_ABOUT_VERSION}")
target_link_libraries(MapperWidgets PUBLIC Mapper Qt${QT_VERSION_MAJOR}::Widgets Qt${QT_VERSION_MAJOR}::Network)

# Check actual target availability. For example, the OpenGL option can
# be ON while the EGL development package is missing.
foreach(backend MapperMetal MapperD3D11 MapperOpenGL)
  if(TARGET ${backend})
    target_link_libraries(MapperWidgets PUBLIC ${backend})
  endif()
endforeach()

#------------------------------------------------------------------------------
# 8. Desktop executable, Qt resources and native icons
#------------------------------------------------------------------------------
# Share these resource manifests with the test executables. AUTORCC
# compiles each .qrc into the executable so Qt can load artwork from
# resource paths regardless of the working directory.
if(INDX_APP_STORE)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin" OR CMAKE_VERSION VERSION_LESS 3.24)
    message(FATAL_ERROR "INDX_APP_STORE requires macOS and CMake 3.24 or newer")
  endif()
  include(cmake/AppStore.cmake)
endif()
set(MAPPER_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/resources/Studio.qrc"
                     "${CMAKE_CURRENT_SOURCE_DIR}/resources/Targets.qrc")

if(INDX_APP_STORE)
  # Keep the profile data and grouping keys but replace vendor photography.
  list(REMOVE_AT MAPPER_RESOURCES 1)
  list(APPEND MAPPER_RESOURCES "${CMAKE_CURRENT_BINARY_DIR}/StoreTargets.qrc")
endif()
# WIN32 selects the graphical subsystem on Windows. MACOSX_BUNDLE creates
# the .app layout on macOS. Linux produces a regular executable. Keep the
# bundle identifier stable across releases.
add_executable(${PROJECT_NAME} WIN32 MACOSX_BUNDLE src/Main.cpp ${MAPPER_RESOURCES})
set_target_properties(${PROJECT_NAME} PROPERTIES AUTORCC ON
  MACOSX_BUNDLE_BUNDLE_NAME "${PROJECT_NAME}"
  MACOSX_BUNDLE_GUI_IDENTIFIER "com.saltcitysoftware.3MFColorMixMapper"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE MapperWidgets)

# Attach platform artwork after the executable exists and before defining
# the install rules. See Icons.cmake when replacing the application icon.
include(cmake/Icons.cmake)

#------------------------------------------------------------------------------
# 9. Installation and portable Release packages
#------------------------------------------------------------------------------
# Choose a default for the first configure of a build directory. CMake
# caches the option, so pass -DINDX_PORTABLE=ON or OFF to change it later.
# The automatic path expects a native desktop build, shared Qt and CMake
# 3.24 or newer for the deployment steps.
# Keep development builds available on toolchains without portable deployment.
get_target_property(_qt_type Qt${QT_VERSION_MAJOR}::Core TYPE)
set(_portable_default OFF)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.24 AND NOT CMAKE_CROSSCOMPILING
    AND NOT _qt_type STREQUAL "STATIC_LIBRARY"
    AND (WIN32 OR APPLE OR CMAKE_SYSTEM_NAME STREQUAL "Linux"))
  set(_portable_default ON)
endif()
option(INDX_PORTABLE "Bundle dependencies and package Release builds" ${_portable_default})
if(INDX_APP_STORE AND NOT INDX_PORTABLE)
  message(FATAL_ERROR "Store staging needs -DINDX_PORTABLE=ON for dependency deployment")
endif()
if(INDX_PORTABLE)
  # Portable.cmake defines install rules and the Release distribution
  # target. StageRelease.cmake and Deploy.cmake prepare the files for
  # CPack to produce a macOS DMG, Windows ZIP or Linux tar.gz archive.
  include(cmake/Portable.cmake)
else()
  # Ordinary installation places the app bundle at the install prefix
  # or the executable in bin/. Dependencies must be available separately.
  install(TARGETS ${PROJECT_NAME} BUNDLE DESTINATION . RUNTIME DESTINATION bin)
endif()

#------------------------------------------------------------------------------
# 10. Test registration and local verification
#------------------------------------------------------------------------------
# CTest provides BUILD_TESTING. The test directory consumes the libraries,
# resources and optional backend targets defined above. Register new cases
# in test/CMakeLists.txt so ctest and the release workflow can find them.
#
# Run these commands from the repository root for a local test build
# without packaging. See README.md for platform prerequisites.
#
#   cmake -S . -B build -DBUILD_TESTING=ON -DINDX_PORTABLE=OFF
#   cmake --build build --config Release --parallel
#   ctest --test-dir build -C Release --output-on-failure
include(CTest)
if(BUILD_TESTING)
  add_subdirectory(test)
endif()

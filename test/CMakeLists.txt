set(CMAKE_AUTORCC ON)
add_executable(MapperTests ProjectTests.cpp ${MAPPER_RESOURCES})
target_link_libraries(MapperTests PRIVATE Mapper)
add_test(NAME ProjectRoundTrip COMMAND MapperTests)

add_executable(PreviewTests PreviewTests.cpp ${MAPPER_RESOURCES})
target_link_libraries(PreviewTests PRIVATE MapperWidgets)
if(TARGET MapperMetal)
  add_test(NAME MetalPreviewRoundTrip COMMAND PreviewTests "${CMAKE_CURRENT_SOURCE_DIR}/data/ColorBars.3mf")
  set_tests_properties(MetalPreviewRoundTrip PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1;QT_AUTO_SCREEN_SCALE_FACTOR=0;INDX_REQUIRE_METAL=1;INDX_FORCE_CPU=0")
elseif(TARGET MapperD3D11)
  add_test(NAME D3D11PreviewRoundTrip COMMAND PreviewTests "${CMAKE_CURRENT_SOURCE_DIR}/data/ColorBars.3mf")
  set_tests_properties(D3D11PreviewRoundTrip PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1;QT_AUTO_SCREEN_SCALE_FACTOR=0;INDX_REQUIRE_D3D11=1;INDX_FORCE_CPU=0")
elseif(TARGET MapperOpenGL)
  add_test(NAME OpenGLPreviewRoundTrip COMMAND PreviewTests "${CMAKE_CURRENT_SOURCE_DIR}/data/ColorBars.3mf")
  set_tests_properties(OpenGLPreviewRoundTrip PROPERTIES ENVIRONMENT
    "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1;QT_AUTO_SCREEN_SCALE_FACTOR=0;INDX_REQUIRE_OPENGL=1;INDX_FORCE_CPU=0")
endif()
add_test(NAME PreviewRoundTrip COMMAND PreviewTests "${CMAKE_CURRENT_SOURCE_DIR}/data/ColorBars.3mf")
set_tests_properties(PreviewRoundTrip PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1;QT_AUTO_SCREEN_SCALE_FACTOR=0;INDX_FORCE_CPU=1")

# Exercise application startup and asynchronous load through the real event loop.
add_executable(WindowTests WindowTests.cpp ../src/Main.cpp ${MAPPER_RESOURCES})
target_link_libraries(WindowTests PRIVATE MapperWidgets)
add_test(NAME WindowControls COMMAND WindowTests "${CMAKE_CURRENT_SOURCE_DIR}/data/ColorBars.3mf")
set_tests_properties(WindowControls PROPERTIES TIMEOUT 90 ENVIRONMENT
  "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1;INDX_FORCE_CPU=1")

add_executable(UnitTests UnitTests.cpp)
target_link_libraries(UnitTests PRIVATE Mapper)
foreach(case IN ITEMS OpticalMix FilamentCatalog PaintLeaves InvalidPaint PlateNames PhysicalTools VirtualTools ModelValues)
  add_test(NAME Unit.${case} COMMAND UnitTests ${case})
  set_tests_properties(Unit.${case} PROPERTIES LABELS "unit")
endforeach()
set_tests_properties(ProjectRoundTrip PreviewRoundTrip WindowControls PROPERTIES LABELS "integration")

find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
add_executable(MapperCases MapperCases.cpp ${MAPPER_RESOURCES})
target_link_libraries(MapperCases PRIVATE Mapper Qt${QT_VERSION_MAJOR}::Test)
# Register every Qt test slot separately so CTest identifies individual failures.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS MapperCases.cpp)
file(STRINGS MapperCases.cpp case_lines REGEX "^   void [A-Za-z0-9_]+\\(\\)$")
foreach(line IN LISTS case_lines)
  string(REGEX REPLACE "^   void ([A-Za-z0-9_]+).*" "\\1" case "${line}")
  add_test(NAME Unit.${case} COMMAND MapperCases ${case})
  set_tests_properties(Unit.${case} PROPERTIES LABELS "unit")
endforeach()

# Use a local model to exercise the multi-million-face path without putting
# a large asset in Git or adding a multi-gigabyte test to routine CI jobs.
set(INDX_LARGE_OBJ "" CACHE FILEPATH "Optional colored OBJ with over three million triangles")
if(INDX_LARGE_OBJ)
  add_executable(LargeObjTest LargeObjTest.cpp)
  target_link_libraries(LargeObjTest PRIVATE Mapper)
  add_test(NAME LargeObjRoundTrip COMMAND LargeObjTest "${INDX_LARGE_OBJ}")
  set_tests_properties(LargeObjRoundTrip PROPERTIES LABELS "integration;large" RUN_SERIAL TRUE TIMEOUT 1200)
endif()

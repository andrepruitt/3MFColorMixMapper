# Tests

Run these commands from the repository root. Use an out-of-source build.
The test targets use the same libraries and Qt resources as the desktop executable.

```sh
cmake -S . -B build-tests -DBUILD_TESTING=ON -DINDX_PORTABLE=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --config Release --parallel
ctest --test-dir build-tests -C Release --output-on-failure
```

Use `-L unit` to select the six small unit cases. Use `-L integration` for the
three portable application tests. The full run also exercises the GPU backend
if it was enabled at configuration time. A GPU test requires the corresponding
device and driver. The Linux command below allows software OpenGL on Mesa.

| Case | Behavior checked |
| --- | --- |
| Unit.PaintLeaves | All 256 paint leaf values, legacy and Studio extensions |
| Unit.InvalidPaint | Truncation, invalid digits, overflow and negative IDs |
| Unit.PlateNames | Multi-dot filenames, sparse plate IDs and conversion state |
| Unit.PhysicalTools | Exact matches, many-to-one assignments and hidden slot retention |
| Unit.VirtualTools | Recipe validation, gradient detection, IDs and destination colors |
| Unit.ModelValues | XML field precedence, numeric conversion and transform limits |
| ProjectRoundTrip | Archive I/O, slicer conversion, plate isolation, printer profiles and color mapping |
| PreviewRoundTrip | CPU projection, picking, part edits, color changes and undo history |
| WindowControls | Real startup, isolated preferences, dialogs, mapping controls, save, drop, cancel and plate switching |
| MetalPreviewRoundTrip, D3D11PreviewRoundTrip or OpenGLPreviewRoundTrip | Platform-specific rendering, depth, picking and preview behavior |

The files under `data/` are read-only fixtures. ColorBars supplies eight parts.
Rocket tests painted geometry. Plates is a synthetic Studio ZIP with plates 1
and 4 occupied and plate 2 empty. It deliberately omits image data to exercise
thumbnail generation. Other archive variants are created in temporary folders.
No network connection or installed slicer is required.

## Measure function coverage on Linux

Use a fresh directory for a new measurement, with Python 3 and a matching
GCC and gcov toolchain supporting JSON on standard output (tested with GCC 14).

```sh
cmake -S . -B build-coverage -DBUILD_TESTING=ON -DINDX_PORTABLE=OFF \
  -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS_DEBUG="-O0 -g --coverage"
cmake --build build-coverage --parallel
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 INDX_ALLOW_SOFTWARE_GL=1 \
  ctest --test-dir build-coverage --output-on-failure
python3 test/FunctionCoverage.py build-coverage --list
```

Without `--list`, the report prints only missing functions and the total.
The script fails if any reported function has zero calls. Counts combine the
unit, archive, window and preview tests. gcov records functions emitted in
this build under `inc/` and `src/`. Test code, dependencies, generated Qt
sources, standard library and QtPrivate symbols are excluded. Counts vary by
compiler, Qt version and enabled backend. Function execution does not measure
branch coverage or guarantee that every result was independently asserted.

### Optional large OBJ regression

Use a local colored OBJ with over three million triangles. This test needs several GB of available memory and temporary disk space. It creates a temporary 3MF, verifies the mapped faces, reopens it and removes it automatically.

```sh
cmake -S . -B build-large -DBUILD_TESTING=ON -DINDX_PORTABLE=OFF -DCMAKE_BUILD_TYPE=Release \
  -DINDX_LARGE_OBJ:FILEPATH="/absolute/path/to/large.obj"
cmake --build build-large --config Release --target LargeObjTest --parallel
ctest --test-dir build-large -C Release -R LargeObjRoundTrip --output-on-failure
```

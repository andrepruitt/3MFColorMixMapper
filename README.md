<img align="right" src="resources/Mapper.png" width="96" alt="3MFColorMixMapper icon">

# 3MFColorMixMapper

**See how a multicolor model will look with the filament you have loaded.** Open a 3MF project or Wavefront OBJ model, match its colors to your printer’s spools, and compare the original and mapped models side by side. Save a separate 3MF to open in PrusaSlicer.

Developed by **Salt City Software** for macOS, Windows and Linux.

[Download a release](https://github.com/andrepruitt/3MFColorMixMapper/releases) · [Try the rocket](#try-the-rocket) · [Prusa 3MF metadata](#inside-a-prusaslicer-3mf-project) · [How ColorMix works](#how-prusa-colormix-works) · [User guide](docs/UserGuide.md) · [Build from source](#build-from-source)

![Rocket.3mf in the main window. The original white rocket has red fins. The mapped rocket has a blue body, yellow fins and an orange window. Four source rows point to an eight-spool printer.](docs/screenshots/overview.png)

*The nose and fins share the same red source color. Mapping red to T8 turns both yellow. You can also change the nose independently.*

## Three steps to a mapped project

1. **Printer** — Choose a saved profile, click the printer card to select a machine and nozzle, then click each spool to set its loaded color. [See printer setup](docs/screenshots/printer.png).
2. **Map colors** — Opening a file takes you here using the current profile. Compare the two views, run **Auto-match** or assign colors by hand. The **•••** menu beside **Color mapping** contains **File colors**, **Use author colors**, **Clear selection**, **Reset parts** and **Reset mapping**.
3. **Review & save** — Check the suggested filename and assignments. Review any warnings about shared tools, part overrides or file conversion. Choose **Edit mapping** to make changes or **Save mapped 3MF** to open Save As. [See the review screen](docs/screenshots/review.png).

Use the step buttons to move between screens. Navigation preserves your edits and undo history.

## Try the rocket

The repository includes [Rocket.3mf](test/data/Rocket.3mf). Open it with **Open** or drag it onto the window. You can try the entire workflow without connecting a printer.

1. Open **Colors & tools**. Choose your printer’s filament slot count and set each loaded spool color. Click **Apply**.
2. Choose **All matching parts**. Click the red nose in **Original**, then click a spool. Watch the nose and fins change together in **Mapped**. The dropdown in the red row shows the new assignment.
3. Switch to **Clicked area only**. Click the nose again, then choose a different spool. The fins keep their previous color. Use **Undo** and **Redo** to compare.
4. Drag either model to rotate both. Scroll to zoom, Shift-drag to pan, and double-click to reset the view.
5. Choose **Review & save**, then **Save mapped 3MF**. The suggested filename is `Rocket_mapped.3mf`. Open the result **as a project** in PrusaSlicer and review the printer, nozzle, materials and sliced preview before printing.

For a larger palette, try [TwelveTools.3mf](Samples/TwelveTools.3mf) with an eight-slot printer. Multiple source colors can share a spool. Check the **Review** step for merged colors before saving.

## Features

### Set up the printer and its filaments

![Colors and tools dialog showing an eight-slot INDX preset, four original colors and eight loaded filaments with editable hex values.](docs/screenshots/tools.png)

**Colors & tools** separates three decisions. The left column sets the number of physical slots, the middle column edits colors for the open project, and the right column records what you loaded. Click a swatch or enter a hex color. Each printer profile supports **1–36 physical slots**.

Use the **Profile** dropdown in **Printer** to switch printers. **Manage** lets you create, rename, duplicate or delete profiles. To move your setup to another computer, choose **Export all profiles**, copy the JSON file, then choose **Import profiles** there.

### Save a filament for each tool

Choose **Filaments…** beside **Loaded filament** on the Printer or Map colors screen. Select a tool on the left. Enter details manually or select **OpenPrintTag** or **HueForge** and click **Check for updates** to install that catalog. Search for a product such as `Prusament ColorMix`, choose a result and click **Use for selected tool**. Repeat for other spools and click **Apply** once.

![Filament editor with Prusament PLA ColorMix Cyan on tool 2 and the OpenPrintTag catalog on the right](docs/screenshots/filaments.png)

Clear **Include in Auto-match** to reserve a tool for manual assignments. Spool colors, opacity and transmission distance can affect virtual matches. **Open JSON** displays the currently loaded catalog inside the app. Use **Import JSON…** to install a downloaded catalog. The profile stores a copy of each selection and travels with your profile export. See [catalog updates and offline use](docs/UserGuide.md#filament-catalogs-and-offline-use).

### Choose the printer and nozzle for export

![Target printer gallery with Prusa CORE One INDX 8T selected and an HF 0.4 mm nozzle.](docs/screenshots/target.png)

Click the printer card above the controls. Search the gallery, select a model and nozzle, then click **Use printer**. The active profile remembers that selection and its spool colors across restarts. **Keep original** clears the target override.

The slot presets cover more devices than the export gallery. For example, you can configure a Bambu AMS rack for matching even when there is no corresponding machine preset in the gallery. The app works with project files and does not send commands to a printer.

### Check the author’s colors

![File colors for Rocket.3mf showing the original RGB values, the filament values and the assignments that reference each tool.](docs/screenshots/file.png)

**File colors** shows what the project actually contains. For PrusaSlicer, the mapper prefers the extruder color and falls back to the filament color. Some imported projects contain tool numbers without RGB values. Check any **Suggested** swatches before matching.

Click a source swatch to correct it. **Use author colors** restores recorded colors without changing your spool colors or assignments. To restore just one, choose **Colors & tools → Use original** beside that source.

### Match colors automatically

| Auto-match mode | Use it when |
| --- | --- |
| **Physical colors only** | You want every source assigned to a loaded spool. |
| **Virtual only when needed** | You want to keep close physical matches and use a blend when it improves a missing color. This is the default. |
| **All virtual colors** | You want to try a blend for every source, even when a loaded spool already matches. |

**Auto-match** uses your current source colors. **Changing the mode** restores the plate’s opening source colors, clears custom blends and part overrides, then runs the new match. Undo reverses the change in one step. **Reset mapping** restores the opening assignments and imported recipes using the current rack.

### Change one region and keep the rest

![Clicked area only mode with the rocket nose highlighted in both views. The fins and body are dimmed.](docs/screenshots/part.png)

Click a row to highlight its surfaces in both views. Click the model to identify the corresponding tool. Start an assignment in **Original** and finish it by clicking a physical or virtual spool.

**Clicked area only** follows connected triangles of the same source color within one mesh volume. Check the highlighted boundary before assigning a spool. Linked copies that share a mesh may need to be separated in the slicer first. **Reset parts** removes local overrides and keeps the whole-tool mappings.

### Create Prusa ColorMix virtual tools

![ColorMix editor showing virtual tool V1 made from two parts red on T5 and one part blue on T6.](docs/screenshots/mix.png)

Click **+ ColorMix** or **Edit ColorMix**. Choose two or three spools and set their relative weights, or create a height gradient. Here the weights 2 and 1 give **66.7% red and 33.3% blue**. On an eight-slot printer, V1 is destination T9. Hover over a virtual color to inspect its ingredients.

Under the previews, choose **Blended**, **Physical layers** or **Realistic** for the mapped model. The default **Auto – Print simulation** uses Z at the project layer height or an editable 0.15 mm estimate. Choose **Auto – Best appearance** to compare three layer directions, or select X, Y or Z manually. These controls affect only the preview. Scroll over a detail to inspect the filament sequence. Blended uses one swatch for a gradient. The other views follow its color stops. [See preview controls and limits](docs/UserGuide.md#inspect-colormix-layers). Check the layers in a ColorMix-capable PrusaSlicer before printing. A project can have up to 255 physical and virtual destinations combined.

### Import projects and work by plate

| Source | What the mapper reads |
| --- | --- |
| PrusaSlicer | Extruder and filament colors, object and volume assignments, painted triangles and supported ColorMix recipes |
| Bambu Studio and OrcaSlicer | Filament palette, component meshes, object and part assignments, triangle paint and occupied plates |
| Wavefront OBJ | Polygon meshes, object and group names, MTL diffuse colors, UV texture samples, vertex RGB and ZBrush MRGB |
| Standard 3MF | Base materials, color groups and supported object or face assignments |
| UltiMaker Cura | Mesh extruder numbers, project settings and available embedded material colors |

For multi-plate Studio projects, choose a thumbnail to open a plate. Switch plates beside the filename. Each plate keeps its edits in memory while the project stays open. Undo history restarts when you switch. **Save each plate separately** before opening another file or quitting. Plate 4 of `Kit.3mf` becomes `Kit_plate4_mapped.3mf`.

Use unsliced projects. Native PrusaSlicer files retain their geometry and unrelated archive entries. Other supported formats are converted to PrusaSlicer projects. Vendor-specific settings, modifiers and custom scripts may not transfer. Review bed placement and print settings after conversion. The previews show model surfaces before slicing.

See the [detailed user guide](docs/UserGuide.md) for printer presets, paint compatibility and conversion limits, or try the [sample projects](Samples/).

### Convert a Wavefront OBJ to a PrusaSlicer project

Extract the download first. Keep the OBJ, MTL and texture images together in their original folder structure. Choose **Open** or drag the OBJ into the window. In **Map colors**, check **••• → File colors** for the imported colors and named material assignments. Edit any placeholder swatches, match to your spools, then choose **Review & save → Save mapped 3MF**. Open `model_mapped.3mf` as a project in PrusaSlicer and verify the size, orientation, placement and print settings.

In **Import OBJ**, confirm the suggested source units, then enter the desired X, Y or Z dimension in millimeters. The other two dimensions follow automatically. The preview and exported project use the same physical size. Textures and gradients become discrete filament regions. See [OBJ import details](docs/UserGuide.md#wavefront-obj-import) for supported records, color priority and limits.

## Inside a PrusaSlicer 3MF project

A PrusaSlicer project is a ZIP archive that can carry the meshes, their placement, tool assignments, filament colors, printer preset, nozzle sizes and print settings together. A 3MF exported from a CAD program may contain only geometry and material colors. When you load a mapped file in PrusaSlicer, choose **Open as project** so the slicer reads the project settings as well as the meshes. Check the printer, nozzle, materials and sliced layers before printing.

The mapper answers two separate questions. **Which tool prints this surface?** And **what color does that tool represent?** The answers can come from different files inside the archive.

| Archive entry | What the mapper reads |
| --- | --- |
| `Metadata/Slic3r_PE.config` | Global settings such as `printer_settings_id`, `printer_model` and `nozzle_diameter`. The semicolon-separated colors are in tool order. For each physical tool, the mapper prefers `extruder_colour` and falls back to `filament_colour`. |
| `Metadata/Slic3r_PE_model.config` | Object and volume defaults. For example, `<metadata type="volume" key="extruder" value="1"/>` assigns tool 1 to that volume. |
| `3D/3dmodel.model` | Meshes and placement. The `slic3rpe:mmu_segmentation` attribute encodes painted regions on triangles. Paint can override the volume default, even on just part of a triangle. |
| `Metadata/Prusa_Slicer_full_spectrum.json` | Optional ColorMix data. The mapper supports version 1, including physical tool colors, virtual tool IDs, component tools and their ratios or gradient positions. |

### Follow one color through the rocket

The included [Rocket.3mf](test/data/Rocket.3mf) has a single volume assigned to tool 1. Its palette comes from this line in `Metadata/Slic3r_PE.config`.

```ini
; filament_colour = #F4F4F4;#F5C315;#C82528;#173A5D
```

Tool 1 is white. The third entry, `#C82528`, is red. Triangle paint assigns the nose and fins to tool 3, so the rocket has red details even though its volume defaults to white. In **Map colors**, open **••• → File colors** to inspect the source palette. Map source 3 to a yellow spool in **All matching parts** mode to change both details, or use **Clicked area only** to change just the nose.

To inspect the example without modifying it, run these commands from the repository root on macOS or Linux.

```bash
unzip -l test/data/Rocket.3mf
unzip -p test/data/Rocket.3mf Metadata/Slic3r_PE.config
unzip -p test/data/Rocket.3mf Metadata/Slic3r_PE_model.config
```

## How Prusa ColorMix works

A **physical tool** selects one loaded filament. A **virtual tool** names a recipe that uses multiple physical tools. PrusaSlicer distributes the component colors across printed layers. Viewed from a normal distance, those thin bands can appear to be one color. The printer still feeds a single filament for each of those bands.

For example, assign cyan to T2 and yellow to T3. Create V1 with equal weights and assign it to a leaf. The leaf can appear green without a green spool. On an eight-tool printer the mapper numbers V1 as destination 9. The recipe references T2 and T3 directly, so changing a source dropdown does not change the ingredients. Changing the loaded color of T2 does change V1’s preview.

| Recipe | What you specify | What the preview shows |
| --- | --- | --- |
| Layer blend | Two or three spools and relative weights. Weights of 2 and 1 request about 67% and 33% of the layer mix. | One predicted color. The percentages describe the recipe, not grams of filament. |
| Height gradient | An ordered sequence of colors along the height of the print. | One height-averaged swatch. Inspect the actual transition in the slicer’s layer preview. |

### Why filament choice matters

**Prusament PLA ColorMix** is semi-translucent. Light passes through thin layers, helping adjacent colors blend. **Prusament PLA CMYK** uses more saturated colors that hide infill better but can show more distinct bands. Two spools with the same screen color can therefore give different results in a blend. Surface angle and layer height matter too. A vertical wall and a flat top can look quite different with the same recipe.

For a first test, use the actual loaded spool colors, try a 1:1 mix at a layer height of 0.15 mm or less, and print a small sample with both a vertical wall and a sloped face. Compare it under the lighting where the finished print will be displayed. If a specific color is critical, compare the sample with a solid spool before committing to a large print.

### What Auto-match can predict

The bundled [Prusa FDM Mixer](third_party/prusa_fdm_mixer/prusa_fdm_mixer.hpp) takes **two inputs per component** — an sRGB color (`#RRGGBB`) and its share of the mix. The mapper normalizes the weights to total 100%. The mixer estimates the apparent color using a model calibrated on printed samples. Auto-match compares candidate colors with the requested source using CIEDE2000, a measure of perceptual color difference. Smaller differences indicate closer predicted matches.

**Color mapping → ••• → Use filament optics (experimental)** is enabled at startup. For layer blends, the mapper estimates the relative visibility of each filament from opacity, transmission distance and nominal project layer height. It adjusts the shares passed to the predictor. The saved recipe still contains the requested physical ratios. Auto-match can select different ratios when the predicted color changes.

Open **ColorMix** to check which estimate is active. To compare with the standard Prusa estimate, turn off filament optics. Toggling updates the display and leaves assignments intact. Run **Auto-match** again to search with the selected model. See [data sources and limitations](docs/UserGuide.md#experimental-filament-optics).

This correction is a heuristic. It has not been calibrated against printed samples. Check a small test print under the intended lighting before relying on it.

**Further reading** · [Saving a PrusaSlicer project](https://help.prusa3d.com/article/saving-projects-as-3mf_1773) · [Prusa’s ColorMix and CMYK print comparisons](https://blog.prusa3d.com/prusament-pla-colormix-print-45-color-shades-using-just-five-filament-spools-and-more_137835/) · [Prusa FDM Mixer model and calibration](https://github.com/prusa3d/prusa-fdm-mixer)

## Build from source

Choose your platform. Each recipe installs the build dependencies, compiles a Release build, creates a distribution package and runs the portable tests. If you already cloned this repository, enter its directory and skip the clone command.

[macOS](#macos) · [Windows](#windows) · [Linux](#linux) · [Testing and troubleshooting](#testing-and-troubleshooting)

The recipes use **CMake 3.24 or newer**, **Qt 6** with Widgets, XML and Network, a C++17 compiler, Git and **libzip**. The Prusa FDM Mixer is bundled. GPU acceleration uses Metal on macOS, Direct3D 11 on Windows and OpenGL with EGL on Linux. The app falls back to CPU rendering when necessary.

### macOS

Install the Apple command line tools in Terminal and finish the installation prompt.

```bash
xcode-select --install
```

Install [Homebrew](https://brew.sh/) if needed. Follow its instructions to add `brew` to your shell, then run the following commands.

```bash
brew install cmake qt libzip pkg-config
git clone https://github.com/andrepruitt/3MFColorMixMapper.git
cd 3MFColorMixMapper

cmake -S . -B build-mac \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DINDX_PORTABLE=ON \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix libzip)" \
  -DLIBZIP_ROOT="$(brew --prefix libzip)"
cmake --build build-mac --config Release --parallel
ctest --test-dir build-mac -C Release -L '^(unit|integration)$' --output-on-failure
open build-mac/3MFColorMixMapper.app
```

Find the **DMG** in `build-mac/dist/`. Open it and drag **3MFColorMixMapper** to **Applications**. The CMake configuration searches for `macdeployqt` automatically.

### Windows

Use **64-bit PowerShell** and the Microsoft compiler. Install these components first.

1. Install [Visual Studio 2022 or Build Tools 2022](https://visualstudio.microsoft.com/vs/older-downloads/). Select **Desktop development with C++**, the MSVC v143 x64 tools and a Windows SDK.
2. Install Git and CMake with the commands below. Reopen PowerShell so both commands are on your PATH.

```powershell
winget install --id Git.Git --exact
winget install --id Kitware.CMake --exact
```

3. Run the [Qt Online Installer](https://www.qt.io/download-qt-installer-oss). Select **Qt 6 → MSVC 2022 64-bit**. Use the installed kit directory for `$Qt` below. The example uses Qt 6.8.3. The directory must contain `bin\windeployqt.exe`.

Install libzip with [vcpkg](https://learn.microsoft.com/en-us/vcpkg/get_started/get-started-msbuild). If you already have vcpkg, set `$Vcpkg` to its directory and skip the vcpkg clone and bootstrap commands.

```powershell
$Qt = 'C:\Qt\6.8.3\msvc2022_64'
$Vcpkg = Join-Path $HOME 'vcpkg'
git clone https://github.com/microsoft/vcpkg.git $Vcpkg
& "$Vcpkg\bootstrap-vcpkg.bat" -disableMetrics
& "$Vcpkg\vcpkg.exe" install libzip:x64-windows
$env:Path = "$Qt\bin;$Vcpkg\installed\x64-windows\bin;$env:Path"

git clone https://github.com/andrepruitt/3MFColorMixMapper.git
Set-Location 3MFColorMixMapper

cmake -S . -B build-win -G "Visual Studio 17 2022" -A x64 `
  -DBUILD_TESTING=ON -DINDX_PORTABLE=ON `
  "-DCMAKE_TOOLCHAIN_FILE=$Vcpkg/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows "-DCMAKE_PREFIX_PATH=$Qt" `
  "-DINDX_QT_DEPLOY_TOOL:FILEPATH=$Qt/bin/windeployqt.exe"
cmake --build build-win --config Release --parallel
ctest --test-dir build-win -C Release -L '^(unit|integration)$' --output-on-failure
& ".\build-win\Release\3MFColorMixMapper.exe"
```

Find the **ZIP** in `build-win/dist/`. Extract the whole archive before running the packaged executable. Keep the DLLs and plugin folders alongside it.

### Linux

These commands target **Ubuntu 24.04** and work on Debian-based systems with the same package names and CMake 3.24 or newer.

```bash
sudo apt update
sudo apt install -y build-essential git cmake binutils pkg-config \
  qt6-base-dev qt6-qpa-plugins qt6-xdgdesktopportal-platformtheme libzip-dev libgl-dev libopengl-dev libegl-dev

git clone https://github.com/andrepruitt/3MFColorMixMapper.git
cd 3MFColorMixMapper

cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=ON -DINDX_PORTABLE=ON
cmake --build build-linux --parallel
ctest --test-dir build-linux -L '^(unit|integration)$' --output-on-failure
./build-linux/3MFColorMixMapper
```

Find the **tar.gz** archive in `build-linux/dist/`. Extract it and use the top-level `3MFColorMixMapper` launcher inside the extracted directory. It sets the library and Qt plugin paths for the packaged application.

### About version

Local builds use the nearest reachable release tag in the form `v1.7` or `v1.7.0`. About shows `1.7.0` at that tag. Three commits later it shows a value such as `1.7.0-3-gabc1234`. Bundle metadata and package names keep the numeric portion. The installed application does not need Git.

An explicit `MAPPER_RELEASE_VERSION` takes priority, including the version passed by GitHub Actions. To clear a cached override and refresh local tags, run the following from the repository root.

```bash
git fetch origin --tags
cmake -S . -B build -U MAPPER_RELEASE_VERSION
cmake --build build --parallel
```

Without Git or a reachable release tag, About shows `0.0.0 (unversioned)`. For an archive build you can supply a known version with `-DMAPPER_RELEASE_VERSION=1.7.0`.

### Testing and troubleshooting

The commands above run eight unit cases and three integration tests. To include the native GPU test, run CTest without the label filter. For example, on macOS run the following command.

```bash
ctest --test-dir build-mac -C Release --output-on-failure
```

The GPU test requires the selected backend to work. It can fail on a headless machine even when CPU previews work. See the [test guide](test/README.md) for headless Mesa testing and function coverage.

| Problem | What to check |
| --- | --- |
| CMake cannot locate Qt | Point `CMAKE_PREFIX_PATH` at the kit containing `lib/cmake/Qt6`. Start a fresh build directory when changing compilers or Qt kits. |
| CMake cannot locate libzip | Install the development package. On macOS, check `brew --prefix libzip`. On Windows, supply the vcpkg toolchain on the first configure. |
| Packaging fails during development | Reconfigure with `-DINDX_PORTABLE=OFF` to build the application without creating a package. |
| The preview appears slow | Hover over it to see the active renderer. Set `INDX_FORCE_CPU=1` before launch to compare CPU rendering. |

For distribution, build on each target operating system. See [packaging and GitHub releases](PACKAGING.md) for deployment checks, manual workflow runs and release tags.

## Repository layout

| Directory | Contents |
| --- | --- |
| [src](src/) and [inc](inc/) | Application implementations and headers |
| [resources](resources/) | Images, Qt resource files and printer definitions |
| [test](test/) | Tests, coverage tools and 3MF fixtures |
| [Samples](Samples/) | Projects for manual evaluation |
| [cmake](cmake/) | Dependency deployment and packaging |
| [third_party](third_party/) | Bundled dependencies and [Prusa FDM Mixer license](third_party/prusa_fdm_mixer/LICENSE) |

## Mac App Store distribution

The optional [Store build and signing guide](docs/MacAppStore.md) covers sandbox access, local packaging, TestFlight and the separate manual workflow. Normal GitHub releases continue to use the existing DMG, ZIP and tar.gz packages.

# 3MFColorMixMapper

Open a PrusaSlicer, Bambu Studio, OrcaSlicer, UltiMaker Cura or standard 3MF file, match its colors to 1–36 filament slots, and save a separate project. Tool numbering starts at 1.

## Source layout

Production implementations live in `src/` and headers in `inc/`. The application
and tests share the Mapper and MapperWidgets libraries. Qt images, printer
presets and resource collections live in `resources/`. The upstream color mixer
stays under `third_party/` with its license. Packaging scripts remain in `cmake/`.

Use [Samples](Samples/) for manual experiments, including TwelveTools.3mf.
See the [test guide](test/README.md) for the automated fixtures, CTest suites
and function coverage. Reconfigure existing builds from the repository root
after applying the layout change.

## Portable releases

On macOS, Windows and Linux, native Release builds with shared Qt and CMake 3.24+ automatically create a portable package (macOS DMG, Windows ZIP or Linux tar.gz) in the build's `dist` directory. See [PACKAGING.md](PACKAGING.md) for prerequisites and platform commands. Use `-DINDX_PORTABLE=OFF` for an application-only build.

![Rocket preview with changed tool assignments](resources/Preview.png)

## Prusa ColorMix virtual extruders

1. Open a project and select a printer with at least two physical spools. Set their actual colors in **Colors & tools**.
2. Click **+ ColorMix** beside the printer name. Choose two or three spools. For a layer blend enter relative weights, such as 2 and 1 for a two-thirds blend. A height gradient places the selected colors at evenly spaced heights in the order shown.
3. Click **Apply**. Use the V buttons or mapping dropdowns for whole tools or select **Part only**, click the original model, then click a V button. Auto-match considers virtual colors alongside real spools. Each Apply is one undo step.
4. Save a mapped 3MF. Open it as a project in a ColorMix-capable PrusaSlicer and check the profile, nozzle diameters and sliced layer preview. The mapper reuses existing nozzle diameters, repeating the first for extra slots, or uses 0.4 mm when missing. Studio conversions without a target use 0.4 mm placeholders.

Recipes belong to the open plate and saved project. V1 is T9 on eight physical slots or T37 on 36. The combined limit is 255 destinations. Changing physical spool colors updates the destination previews. Recipes refer directly to physical slots, independently of source dropdowns. Use **Edit ColorMix** to change the inputs. To remove a recipe select the last one and click **Remove last**. Removing it clears its whole-tool assignments and returns individual parts to their defaults.

### Auto-match modes

Changing the mode in **Color mapping** immediately restores the active plate's opening source colors, clears custom recipes and part overrides, and runs the selected match using the current printer spools. **Undo** restores the previous mode and edits together. If matching fails, the previous settings remain intact. Press **Auto-match** to rerun the current mode with your current source colors. The mode applies to both physical and virtual source tools, including files without any ColorMix recipes.

- **Physical colors only** assigns the nearest loaded spool to each source. Several sources can share a spool. This removes virtual recipes and resets virtual part overrides after confirmation if needed.
- **Virtual only when needed** (default) accepts a loaded color within 2 CIEDE2000 units. Otherwise it uses a blend only when it beats the nearest spool. Matching colors can share a blend.
- **All virtual colors** maps every source to a blend, including colors already on the printer. Use at least two different spool colors. This can shift exact colors, particularly black and white.

**Reset mapping** restores the active plate’s opening source colors, assignments and imported recipes using the current printer and spool colors. It clears custom blends and part overrides. The selected mode stays in place. Use **Undo** to recover the previous mapping in one step.

Auto-match considers imported blends first, then other source colors in tool order. The virtual modes retain custom recipes and part overrides. Each match is one undo step. Review approximations in **Edit ColorMix** before saving. The mapper reads and writes PrusaSlicer FullSpectrum version 1.

The mapper compares two- and three-spool blends using CIEDE2000 color difference. An eight-slot printer uses 5% steps. Larger palettes use coarser steps for triples. Matching keeps the existing mix if no candidate improves it. Previews and export colors use the [Prusa FDM Mixer](https://github.com/prusa3d/prusa-fdm-mixer) (MIT, bundled with C++11 compatibility changes). Gradients appear as one height-averaged color. Actual prints can vary with filament, layer height and lighting.

## Restore the author’s colors

For a PrusaSlicer project, **File colors** shows both color lists from `Metadata/Slic3r_PE.config`. For each tool, Original uses `extruder_colour` first and falls back to `filament_colour` if the display color is missing or invalid. Empty entries keep their tool numbers. The table includes unused colors and identifies references from objects, parts, triangle paint, settings and ColorMix. Only referenced source tools require mapping. ColorMix inputs are configured through their recipes.

For printable parts, explicit `slic3rpe:mmu_segmentation` paint in `3D/3dmodel.model` overrides the volume assignment in `Metadata/Slic3r_PE_model.config`. Unpainted regions inherit the volume tool or the object tool. A zero assignment inherits its parent.

The file palette stays available after manual edits. In **Color mapping**, click **Use author colors** to restore those colors for the current plate. Hover over a source name to see the file value. A single Undo reverses the entire restore. The button is disabled if none of the current sources have a recorded color. Missing file colors keep their current values.

For one source, open **Colors & tools**, click **Use original** beside the source, then **Apply**. The swatch on the button shows the color in the file. If no color was recorded, **Reset** returns that source to Unknown.

Restoring colors updates Original and preserves loaded spools, tool assignments and part overrides. Use **Auto-match** separately if you want to recalculate assignments. A previously mapped export only contains the palette saved in that file. Open the original project to recover earlier colors.

## Choose a target printer for the mapped 3MF

1. Before or after opening a project, click the printer photo or **Change printer** at the top of the right-hand tool panel. The picker scrolls to the current printer and marks it with an orange border and a check. Unrecognized printers use a generic icon. If only the model is recognized, choose the nozzle before applying a replacement. Profiles created with older versions start with **Keep original**.
2. Search for a printer such as **INDX**, choose its photo, check the nozzle variant and click **Use printer**. HF indicates high flow. If the physical slot count changes, confirm creation of a separate rack copied from the active colors. Check the loaded spools and remap any cleared assignments. Undo restores the previous rack and mappings.
3. Save the mapped project. Open it as a project in PrusaSlicer. Check the machine, nozzle, print and material profiles, custom commands, bed placement and sliced preview before printing.

The picker bundles 35 printer choices and 61 presets. [Image and profile sources](resources/targets/Sources.md) are included. The larger Colors & tools list also includes feeders and capacity presets that have no matching machine profile here. **Use printer** saves the exact printer and nozzle variant with the active profile. The app restores them on startup, profile changes and subsequent project loads. To keep two nozzle sizes for one printer, use **Colors & tools → Save as** to copy the profile, apply it, then choose a different nozzle in **Change printer**. The original profile keeps its selection.

**Keep original** clears the saved target for the active profile. That profile follows each file’s embedded printer and keeps its filament colors. A missing or incompatible preset also falls back to this behavior. Undo and redo update the saved selection.

Selecting a target replaces known machine options in Metadata/Slic3r_PE.config, including the printer settings ID, model, variant, nozzle diameters, bed shape and machine G-code. The app preserves mapped colors and retains unrelated print and material options, which can be incompatible with a different machine. It does not move or scale models or install presets in PrusaSlicer. A customized profile may be shown as modified.

## Printer profiles

Use the **Profile** dropdown below the printer photo to switch saved profiles before or after opening a 3MF. Each entry shows its slot count. Switching restores the target printer, nozzle and loaded colors. Existing assignments keep their slot numbers where possible. The app warns before clearing incompatible assignments or ColorMix recipes. Cancel keeps the current profile. Undo and redo include profile switches. Use **Manage** next to the dropdown for these actions.

- **Create profile** starts a new rack with 1–36 slots, default colors and **Keep original**. Click the printer photo to set the target and nozzle.
- **Rename profile** changes the active profile’s name. Names must be unique, ignoring case, and contain 1–64 characters.
- **Duplicate profile** makes an independent copy of the active printer, nozzle, slot count and all stored colors, including hidden slots.
- **Delete profile** asks for confirmation and names the profile that will become active. The last remaining profile cannot be deleted.

New and duplicated profiles become active immediately. Changes are saved automatically. Undo and redo also restore the previous selection, mappings and any affected ColorMix recipes.

For the software version and developer, choose **About 3MFColorMixMapper** in the application menu on macOS or the **Help** menu on Windows and Linux.

Open **Colors & tools** before or after opening a project. The first launch uses your previous tool count and spool colors as **My printer**. If there are no saved settings, it starts with eight slots. Use **Rename** to identify the printer.

1. Select a preset on the left to set the number of available filament positions. It leaves the loaded colors alone. Adjust the count from 1 to 36 for a custom printer.
2. Click a swatch or paste six hexadecimal digits with or without #. The center column corrects colors for the open 3MF. The right column sets the printer's loaded filaments.
3. Use **Save as** to put the current printer settings in a separate named profile. Use a different name for each physical machine, even if they have the same model. To update an existing printer, select its name from the dropdown and edit its colors.
4. **Apply** saves the staged changes to all profiles and activates the selected printer. **Cancel** discards all changes made in the dialog. Run **Auto-match** separately if you want new assignments.

Switching the name dropdown loads that printer's colors and slot count. Edits to other printers stay in the dialog until Apply. **Delete** removes the selected profile after confirmation and Apply. Keep at least one printer. Undo and redo cover the complete applied change, including profile switches, names and deleted profiles. As before, opening a new project clears edit history.

The app remembers the active profile locally across restarts. The pencil on a spool also updates that printer. Hidden slots retain their last colors separately for each printer. Source swatches, project meshes and mapping assignments stay out of the saved printer profiles. The original file remains unchanged.

### Transfer profiles between computers

1. On the source computer, choose **Manage → Export all profiles** or **Export current profile**. Save the JSON file. You can do this without opening a 3MF.
2. Copy the file to the other computer. Use a version of 3MFColorMixMapper with the same printer presets available.
3. Choose **Manage → Import profiles**, open the JSON file and review the summary. Select **Switch to** to activate the profile that was active at export. Leave it unchecked to keep your local selection.
4. Click **Import**. The app saves the merged profiles automatically. Undo reverses the entire import while the current undo history is available.

The file includes profile names, slot presets and counts, all 36 stored colors per printer (including hidden slots), and the selected printer and nozzle ID. The destination uses its own bundled printer definitions. Project files, mappings, ColorMix recipes and other application preferences stay on the original computer.

Import keeps local profiles, skips identical entries and appends a number such as **(2)** to a conflicting name. Invalid data, incompatible presets or files over 8 MiB are rejected before any profile changes are applied.

### Presets

Open **Colors & tools** and search for a model, feeder or slot count. For example, enter **H3C 9**, click **Bambu Lab H3C · AMS H3**, then set T1 through T9 to the loaded colors. Choose **Save as…** and name the printer before **Apply** to keep your current printer as a separate profile. Switching presets only sets the count. It does not detect or replace the filament colors. The icon badge is the number of selectable filament inputs, which can differ from the number of nozzles.

For the [Bambu Lab H3C](https://blog.bambulab.com/tool-changer-game-changer-bambu-lab-presents-h3c-the-defining-new-generation-of-3d-printers/), the standard configuration has nine tools. With expansion, tool 1 feeds from the added AMS hardware. For banks of four, count eight direct inputs plus four per bank. Match the logical slot order to your slicer. These are capacity presets, not hardware routing instructions.

| Equipment or kit | Filament slots |
| --- | --- |
| [Prusa CORE One / One+ / One L with INDX](https://www.prusa3d.com/p/bondtech-indx/) | 4, 8 |
| Prusa MMU3 on CORE One or MK series, MMU2S on MK3S | 5 |
| Prusa XL | 2, 5 |
| Bambu Lab H3C with AMS H3 or added AMS banks | 9, 12, 16, 20, 24 |
| [Bambu Lab H2C](https://blog.bambulab.com/bambu-lab-h2c-where-multi-material-vortek-system-meets-engineering-precision/) | 5, 7, 24 |
| Bambu Lab H2D / H2S / X2D | H2D 2, 5, 8, 24 · H2S 4, 24 · X2D 2, 5 |
| Bambu Lab A1 / A1 mini with AMS lite, P1 series, P2S, X1C / X1E with one AMS | 4 |
| Compatible Bambu Lab systems with 1–4 AMS banks | 4, 8, 12, 16 |
| [Anycubic Kobra X](https://store.anycubic.com/products/kobra-x-combo-3d-printer) | 4, 7, 11, 15, 19 |
| Anycubic Kobra 3 / 3 Max V2 | 4, 8 |
| Anycubic Kobra S1 / S1 Max with ACE 2 Pro | 4, 8, 12, 16 |
| Creality K1 with CFS-C, K3 KliTek, SPARKX i7 with CFS Lite | 4 |
| Creality K2 family or Hi with CFS | 4, 8, 12, 16 |
| [QIDI Q2 / Plus4 / Max4 with Box](https://qidi3d.com/products/qidi-box) | 4, 8, 12, 16 |
| [Snapmaker U1](https://www.snapmaker.com/snapmaker-u1/specs), Flashforge AD5X, ELEGOO Centauri Carbon 2 / Centauri 2 with CANVAS | 4 |
| [AtomForm Palette 300](https://atomform.tech/) with six-slot RFD-6 banks | 6, 12, 18, 24, 30, 36 |
| Creality Sermoon D3 Pro, Snapmaker J1 / J1s, Flashforge Creator 3 Pro, UltiMaker S3 / S5 / S7, Raise3D E2 / Pro3, Formbot Marathon | 2 |
| Mosaic Palette 3 / 3 Pro / X | 4 / 8 / 8 |
| Co Print KCM, Voron INDX, ERCF v2, BoxTurtle | KCM 4 or 8 · INDX 6 · ERCF 4, 8 or 12 · BoxTurtle 4 |
| Custom printer | 1–36 |

**Paint with any active slot, T1–T36.** Choose **Part only**, click a region in **Original**, then choose its spool. Scroll down the spool panel for higher numbers. Whole-tool dropdowns and Auto-match also use the full rack. The connected-region and linked-copy rules still apply.

For triangle assignments above T16, use a slicer supporting **Prusa MM painting version 2**, such as PrusaSlicer 2.9.8. Older readers can reject these files or show incorrect colors. A large profile alone does not force the new encoding. Reassign every painted region to T1–T16 and save again for version 1 paint. This concerns the triangle data only. Configure an appropriate printer and check the sliced preview before printing.

The importer reads earlier Mapper T17/T18 codes in unversioned and version 1 projects. Studio paint_color uses a different extension and is converted before preview. See the [PrusaSlicer 2.9.8 triangle codec](https://github.com/prusa3d/PrusaSlicer/blob/version_2.9.8/src/libslic3r/TriangleSelector.cpp) and [3MF version handling](https://github.com/prusa3d/PrusaSlicer/blob/version_2.9.8/src/libslic3r/Format/3mf.cpp).

These presets configure available filament slots and colors. They do not connect to a printer or change slicer machine profiles.

If a reduction affects assignments, confirm before applying it. Whole-source destinations on removed tools become unassigned. Affected part overrides revert to their source assignment. Other assignments stay in place. Set missing destinations manually or use Auto-match before saving. Undo restores the prior count, colors, assignments and part overrides together.

## Standard 3MF and UltiMaker Cura

**File colors** shows the colors recovered from the open file, including entries that are absent from the active build. Use the source swatches to correct colors and run Auto-match again, or assign destinations manually.

- **Standard 3MF** reads base materials and color groups. Entries become one-based source tools in resource order, with separate slots for distinct entries even if the RGB values match. An object uses its pid and pindex, and face properties override it. Triangle p1, p2, p3 and the pindex shorthand are supported. Mixed vertex colors become four painted regions, one at each corner and a center using the majority color or the first vertex on ties. This approximates interpolation. Alpha is ignored. The importer supports up to 255 material entries. Textures, composites and multiproperties are unsupported.
- **Cura** reads per-mesh cura:extruder_nr metadata and legacy settings. Extruder 0 maps to T1. A position in an embedded Cura configuration can supply a color or reference a bundled .fdm_material by file stem. Both name.fdm_material and name.xml.fdm_material are recognized. A local-only material profile leaves the file color unknown. No profiles are read from the computer.
- **Output** is a new PrusaSlicer project with geometry and mapped colors. Use millimeter input. Check placement and select the actual printer, nozzle sizes and filament presets before slicing. Without a target the output uses 0.4 mm placeholders. Original machine settings are not transferred.

### Projects with missing colors

When importing a converted format, the mapper gives each assigned tool without a recorded color an editable **Suggested** swatch. The preview and initial automatic match use those colors. Click a swatch to set the desired color and run **Auto-match** again, or select the destination manually. **File colors** shows a dash for a missing color. **Use author colors** restores only colors present in the file.

In the sample pack, OrcaBadge.3mf uses four suggested colors. The weedo_x40.3mf printer bed uses Cura extruder 0 (T1) and the embedded Generic PLA material color #FFC924.

## Convert Bambu Studio and OrcaSlicer projects

1. In **Colors & tools**, choose your destination printer, check the loaded spool colors, and click **Apply**.
2. Open or drop an unsigned, unsliced Studio project saved as a 3MF. Use a project with its Metadata/project_settings.config or Metadata/model_settings.config file. An exported mesh alone can lack the color information.
3. If the project has multiple occupied plates, select one in **Choose a build plate** and click **Open plate**. The application matches known source colors to the selected printer when the project opens. For a blank destination, set its color and use **Auto-match**, or pick a tool manually. If you switch profiles later, use **Auto-match** again to recalculate assignments. Inspect both previews and make any whole-tool or individual-part edits.
4. Choose **Save mapped 3MF**. The suggested name ends in _mapped.3mf. The converter writes a fresh PrusaSlicer project and reopens the temporary archive to verify the preview geometry, mapped faces and profile colors before committing.
5. Open the result as a project in PrusaSlicer. **Select your actual printer, nozzle sizes, filament presets and print settings before slicing.** Without a target the output declares 0.4 mm placeholder diameters to represent the slot count. The mapper profile contains colors and slot counts only. Check bed placement and the sliced preview.

The converter resolves the main 3D/3dmodel.model build, local and external component meshes, build and component transforms, object and part extruder metadata, and paint_color triangle trees. Object IDs are scoped by model file. Component coordinates are baked into volumes. Repeated build items become independent objects. Unpainted surfaces use the assigned part or object tool, falling back to slot 1. Color lookup uses filament_colour and falls back to extruder_colour. Missing colors can be entered manually.

Conversion is limited to millimeter meshes, at most three million expanded preview triangles and 32 MiB per Studio configuration file. Remove negative volumes, modifiers, support-only volumes and non-printable objects first. The converter rejects missing references, unsupported part types and malformed paint. Proprietary process settings, supports, seam data, purge settings, plate layouts, thumbnails and machine scripts do not transfer. Generic texture and material resources are not converted. This is a geometry and color conversion, not a print-ready machine setup.

## Working with multiple plates

For Bambu Studio and OrcaSlicer projects, keep the original Metadata/model_settings.config with its plate and model_instance records. The picker displays each occupied plate number, optional name, and instance count. Empty plates are skipped. A single occupied plate opens directly. The application uses object IDs and zero-based instance numbers to separate repeated copies of a model. Ambiguous duplicate assignments or missing selected instances are rejected.

The gallery loads thumbnails in the background. It uses an embedded plate image when available and renders the plate in its original colors when that image is missing or unreadable. Large meshes may take longer. If a preview is unavailable, you can still choose the plate. Double-click a thumbnail or select it and click **Open plate**. The gallery shows the source project, so review edits in the main mapped preview.

- **Switch** with the plate menu beside the filename. Only the selected build instances contribute geometry, tool assignments and paint to the previews and saved project. External mesh files are read as needed.
- **Edit** each plate separately. Source color corrections, dropdown choices and individual part edits are retained in memory while you switch within the same open file. Undo and redo start fresh after each switch. Printer profiles remain shared. If you change the loaded colors or profile, review the restored tool numbers and use Auto-match to recompute them.
- **Save** each plate you want to keep before opening another project or quitting. For example, plate 4 of Kit.3mf defaults to Kit_plate4_mapped.3mf. The result is a standalone PrusaSlicer project. The original multi-plate file is unchanged.
- **Check placement** in PrusaSlicer. To remove workspace offsets, the importer centers off-bed axes on the source printable area's bounding box. If the bed outline is unavailable, it places the lower XY corner of the group at (5, 5) mm. These translations leave relative spacing, rotation, scale and height unchanged. The destination bed can differ from the source bed.

## Studio controls

The floating toolbar selects orbit or pan, zooms in, toggles enlarged previews and resets the camera. Both views always move together. The **Color mapping** panel pairs each 3MF color with its printer tool. Scroll down for additional sources. Use the dropdown for a direct assignment, or click the source name and then a spool in **Whole tool** mode. Click the round swatch in the 3MF color column or its pencil to open the color picker. Click the number or name to select the source for mapping. Names are approximate. Hover over a pencil to see the exact color code. Matching and export use the exact colors. The count tracks whole-tool mappings. Part overrides remain independent.

Click a spool to assign a pending selection or highlight a printer tool. Click the pencil on the spool to edit its loaded filament color. Click the printer name to open **Colors & tools** and manage profiles. The spool image is embedded in the executable by Qt's resource compiler. Keep Studio.qrc and Spool.png beside CMakeLists.txt when building.

## Open a project

Click **Open**, press Command-O on macOS or Ctrl-O on Windows/Linux, or drop one local .3mf file onto the window. The Open and Save As pickers remember their folders separately. Canceling or failing to load a file leaves the current project and history intact.

Loading runs in the background. The bar estimates progress through file checks, decompression, mesh parsing and assembly. Click **Cancel loading** or press **Esc** to keep the previous project. Once the new project takes over, cancellation is disabled and the bar stays at 99% while the first full-resolution frame renders. It reaches 100% after both panes have been painted. If the mesh cannot be previewed, both panes display the preview notice instead.

## Remap and save

After accepting **Save As**, follow the progress bar at the bottom of the window. It shows copying, tool remapping, compression, verification and writing. **Cancel save** or **Esc** requests cancellation before the final file replacement. Compression may need to finish first. Your mappings and undo history remain available. The bar stays at 100% briefly after a successful open or save.

## More sources than printer tools

The source rows scroll vertically, independently of the active printer tools. The list includes referenced source numbers, even when there are gaps. Sources within the printer count start on their matching printer positions. Higher source numbers start on the nearest known spool color. If the source color is missing, use its dropdown or click the surface and choose a printer tool. Every source needs a destination.

When there are enough eligible tools, **Auto-match** selects distinct tools. Otherwise it assigns each source to its nearest available spool in Oklab space. Several sources can share a tool. Manually adjust the dropdowns to keep important color boundaries distinct. The preview shows the resulting colors. Undo reverses the entire Auto-match in one step.

**Save mapped 3MF** opens the Qt file picker with an editable name ending in _mapped.3mf. When tools are shared, the dialog shows the counts and asks you to **Save and merge**. The original is protected. The active printer colors and supported tool assignments are updated. Select your printer profile and check the sliced preview, since this does not convert the source printer profile or custom G-code.

## Compare before saving

Open test/data/Rocket.3mf to try a four-color painted mesh, or test/data/ColorBars.3mf to try all eight tools. Both are preview fixtures with minimal settings. The rocket uses overlapping shapes and is intended for display testing.

The left view uses the source swatches, including any corrections you make. The right view uses your current dropdowns and printer colors. Both update immediately. Auto-match can make the views look identical when you have the same colors loaded in different positions.

- Drag in either pane to orbit both models. Scroll to zoom. The preview uses fewer pixels while moving and restores full detail after a short pause. Picking uses full detail. Shift-drag or right-drag to pan.
- Double-click either pane or click **Reset view** to restore the camera.
- Drag the horizontal divider to resize the views. **Enlarge preview** hides the controls for inspection. **Show tools** restores them.
- Gray indicates an unknown source color or an inherited, unspecified tool when the viewer displays a warning. Material, finish and lighting can affect physical color.

The software renderer uses Qt alone. Studio projects are first normalized to one model. The renderer supports a single .model member with build transforms, component instances, Prusa object and volume assignments, and whole or subdivided painted triangles. The limit is three million resulting triangles. Larger meshes may rotate slowly. A preview warning leaves mapping available for otherwise supported projects. The view shows surfaces before slicing. It does not perform modifier booleans, simulate toolpaths or infer a printer profile's default tool. Confirm the sliced result in PrusaSlicer.


## Change just one part

Choose **Whole tool** to use the usual source mapping. Choose **Part only** before clicking a surface in **Original** to isolate one region. Inspect the turquoise outline from several angles, then click an active spool. The dropdown continues to show the default for the source. Click **Clear selection** to see all colors together.

A region includes same-source triangles sharing complete edges within one mesh volume. The region stops at a different source color, a volume boundary, or a disconnected shell. In a single continuous surface, adjacent same-color features can be connected. A seam or an edge split differently on each side can separate them. The highlight shows what will change. A linked mesh used by multiple instances needs independent copies before a local edit.

Local edits take priority over the dropdowns and Auto-match. Switching back to **Whole tool** leaves edits in place. To remove a single edit, select its region again in this mode and assign the current dropdown tool. **Reset parts** removes all local edits. Local assignments are saved as PrusaSlicer triangle paint. Reopening the mapped file treats that paint as part of its original colors.

Try test/data/Rocket.3mf. Click the nose in **Original** with the option enabled and assign it to tool 6. The fins keep the default for source 3.

## Undo and redo assignments

**Undo** (Command-Z on macOS) and **Redo** (Shift-Command-Z) follow the order of your edits. Each source or printer swatch change, whole-tool assignment, dropdown change, individual part assignment, and Reset parts action counts as one step. **Auto-match** also counts as one step, even if all rows change. Redo restores the exact tool choices made by Auto-match.

Part overrides stay in place when you change source assignments. Undoing the first override on a part returns it to the current source dropdown. Undoing a printer color change also restores the saved rack and dropdown swatches. Source colors belong to the open project. Editing a swatch leaves the assignments intact until you explicitly match or remap. Camera changes and selections are independent of history. An unchanged assignment preserves the redo list. A new color or mapping edit after Undo clears that list. Saving keeps history available in the current window. Opening a project starts a fresh history.

## Map by clicking the model

1. Click a painted surface in **Original**. All surfaces using its source tool are highlighted. In enlarged view, click **Show tools**.
2. Click an active spool in the printer rack. This updates the source dropdown and the mapped preview. Other sources already using that printer tool keep their assignments.
3. Repeat for another source, then choose **Save mapped 3MF**.

Press Escape or click the background to cancel. In **Whole tool** mode, selecting a source row also prepares a spool assignment. In **Part only** mode, a row highlights the source and you must pick the individual region in **Original** to assign it. Dropdowns always set the whole-tool default.

## Select tools in the previews

Click a numbered source button or a surface in Original to isolate that source. With no pending assignment, click a printer spool to select every source assigned to that destination. Clicking a surface in Mapped also selects its printer tool. Orange borders mark the selection and its linked assignments. Both previews retain the selected surfaces in color while dimming other surfaces. Rotate the model to see hidden faces.

Click empty space, press Escape, click Clear selection or click the selected button again to clear. Unassigned surfaces have no explicit tool to select. Selection affects the preview only.

## Metal previews on macOS

Metal is enabled by default on macOS. Reconfigure CMake after applying the patch.
Hover over a loaded preview to see **Renderer: Apple Metal** or **Renderer: CPU**.
The GPU projects the mesh and computes depth, face IDs and lighting once for both
panes. Qt uses the resulting pixel buffer for colors, highlights and picking.
The first frame includes shader compilation and geometry upload. Large projects
and rapid camera changes still incur a GPU readback and CPU image processing.

Run the hardware check on a Mac with a Metal device.

```sh
ctest --test-dir build -R '^MetalPreviewRoundTrip$' --output-on-failure
```

The Metal test requires a working GPU. The regular preview test forces the CPU
path. The app falls back to CPU if initialization, allocation or rendering fails.
To run once with GPU rendering disabled, launch from the project directory with
`INDX_FORCE_CPU=1 ./build/3MFColorMixMapper.app/Contents/MacOS/3MFColorMixMapper`.
To exclude Metal from the build entirely, configure with `-DINDX_ENABLE_METAL=OFF`.

## Build on macOS

With Xcode Command Line Tools and Homebrew installed, run these commands in the extracted 3MFColorMixMapper directory. The Qt 5 build uses C++11.

```sh
brew install qt@5 libzip cmake pkg-config
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qt@5);$(brew --prefix libzip)"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
open build/3MFColorMixMapper.app
```

If CMake cannot find libzip, run `brew install libzip` and pass `-DLIBZIP_ROOT="$(brew --prefix libzip)"` to the configuration command. CMake also searches Homebrew and MacPorts prefixes directly when package metadata is missing.

If Qt 5 is unavailable, install Homebrew's qt package and replace qt@5 with qt in the configure command. Qt 6 requires C++17. Distribute the .dmg from the build’s `dist` directory. Open it and drag 3MFColorMixMapper.app onto Applications.

## Build on Linux

The Linux preview uses desktop OpenGL 3.3 core through EGL. It uploads each mesh
once and renders a shared face ID and lighting buffer for picking and both previews.
Qt still applies the palettes, highlights and final image composition on the CPU.

Install the OpenGL, EGL and Qt development packages. For Debian or Ubuntu run

```sh
sudo apt install g++ cmake pkg-config qtbase5-dev libzip-dev libgl-dev libopengl-dev libegl-dev
```

On RHEL 9 with the appropriate repositories enabled run

```sh
sudo dnf install gcc-c++ cmake pkgconf-pkg-config qt5-qtbase-devel libzip-devel libglvnd-devel
```

Configure and build from the project directory. Look for the CMake message
**Linux OpenGL preview enabled**.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/3MFColorMixMapper test/data/ColorBars.3mf
```

After opening a project, hover over the preview for **Renderer: OpenGL** or
**Renderer: CPU**. The OpenGL driver name is printed to the terminal.
Missing development files trigger a CPU-only build. If the driver cannot create
the context, compile the shaders, allocate resources or read back a frame,
the application uses the multicore CPU renderer. Known software drivers such as
llvmpipe also default to CPU rendering. Force CPU mode with
`INDX_FORCE_CPU=1 ./build/3MFColorMixMapper` or configure with `-DINDX_ENABLE_OPENGL=OFF`.

**OpenGLPreviewRoundTrip** requires the OpenGL path and will fail on CPU
fallback. Run it in a graphical session with working EGL. **PreviewRoundTrip**
always tests the CPU path. On a headless Mesa system, exercise the shaders
through software explicitly with the following command. This verifies
rendering behavior without measuring physical GPU performance.

```sh
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 INDX_ALLOW_SOFTWARE_GL=1 \
  ctest --test-dir build -R '^OpenGLPreviewRoundTrip$' --output-on-failure
```

## Direct3D 11 previews on Windows

Windows builds enable Direct3D 11 by default. Use Visual Studio with the Windows SDK.
The renderer requests hardware feature level 11.0 and compiles its embedded HLSL
at runtime. The GPU handles projection, depth testing and lighting. Qt uses one
shared readback for both color palettes, selection and picking. Changing a
mapping reuses the existing face IDs.

Hover over the preview after opening a file to see **Renderer: Direct3D 11**
or **Renderer: CPU**. If hardware initialization, shader compilation, resource
allocation or readback fails, the app switches to CPU rendering for the session.
To force the CPU from PowerShell, set `$env:INDX_FORCE_CPU = '1'` before launching.
Use `Remove-Item Env:INDX_FORCE_CPU` to undo that override. Configure with
`-DINDX_ENABLE_D3D11=OFF` for a build without the Direct3D dependencies.

The **D3D11PreviewRoundTrip** test requires a working hardware device and fails
if the app falls back. It checks face IDs, depth ordering, padded rows, resize,
mesh replacement, picking and save/reopen. **PreviewRoundTrip** exercises the
CPU path independently. A machine without a compatible GPU can still run the
application and the CPU tests.

## Build on Windows

With Visual Studio's C++ desktop tools and vcpkg in C:\src\vcpkg, use PowerShell in this directory.

```powershell
C:\src\vcpkg\vcpkg.exe install qt5-base:x64-windows libzip:x64-windows
cmake -S . -B build -A x64 -DCMAKE_TOOLCHAIN_FILE=C:/src/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\3MFColorMixMapper.exe
```

If the platform plugin is missing, use the matching Qt installation's windeployqt.exe on the built executable.

## First run

1. Click the pencils on the spool tiles to record what is physically loaded. The initial values are examples from the supplied program. The app remembers edits using the same QSettings keys as that program.
2. Open test/data/ColorBars.3mf or your own project. The sample contains eight separate bars and minimal metadata for testing. It has no complete printer profile.
3. Click a source color circle or pencil to correct the color used for matching. Set any unknown colors before automatic matching. Manual selection works without these colors.
4. Click **Auto-match**. For this eight-tool sample the app minimizes total Oklab distance using distinct destinations. With the original example rack, the sample maps to tools 6, 8, 1, 3, 7, 5, 2 and 4 in order. Physical filament color can differ from its screen swatch.
5. Override any dropdown. Repeated destinations combine colors after confirmation. Running Auto-match again replaces manual choices.
6. Click **Save mapped 3MF**. The default is ColorBars_mapped.3mf in the last save folder or the default project folder. The app checks the original file for changes and reopens the temporary output to verify the set of tools before committing the copy.
7. Open the result as a project in PrusaSlicer. Select the matching printer profile and confirm material presets, tool numbers and colors in the sliced preview before printing.

## Scope

Supports PrusaSlicer slic3rpe:mmu_segmentation paint, including split faces, explicit extruder metadata in Metadata/Slic3r_PE_model.config, and common feature assignments and display colors in Metadata/Slic3r_PE.config when present. Global feature settings may add tools to the list even when a feature is inactive. Zero means inherited or automatic and is preserved. For native PrusaSlicer inputs, the program leaves geometry and unrelated archive members in place. Existing thumbnails may still show the original colors.

Use projects with explicit tool assignments. Generic 3MF material resources, layer change scripts, custom G-code, implicit default assignments and conversion of printer or filament profiles are outside the mapper's scope. It does not communicate with hardware. Higher source tool IDs are accepted for explicit numeric assignments and for paint representable by the PrusaSlicer encoding. The active destinations run from T1 through the selected tool count. Malformed paint is rejected. The combined uncompressed model and configuration limit is 1 GiB. Allow extra memory and temporary disk space for large projects.

The Linux CPU and Mesa llvmpipe OpenGL tests passed with Qt 5 and Qt 6. Native Direct3D 11 and Metal builds, GPU performance, slicer import and physical printing remain unverified.

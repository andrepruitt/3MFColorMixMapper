# 3MFColorMixMapper user guide

[Overview and build instructions](../README.md) · [Sample projects](../Samples/) · [Packaging](../PACKAGING.md)

## Moving between steps

Start in **Printer** to select a profile, machine and nozzle. Click a spool to edit its color. Open a project to enter **Map colors** with that profile. If you open a file first, you can still select **Printer** and return with **Map colors**. The previews share the same camera across all three steps.

In **Map colors**, the **•••** menu beside **Color mapping** contains **File colors**, **Use author colors**, **Clear selection**, **Reset parts** and **Reset mapping**. Choose **Review & save** to check the current defaults. If a source has no assignment, select a destination in the highlighted row and try again. The review lists whole-tool defaults. Local overrides take precedence, so check the mapped preview as well.

Use **Edit mapping** to go back, or **Save mapped 3MF** to choose the output file. The Save As shortcut opens review first and opens the file dialog when already in review.

## Prusa ColorMix virtual extruders

1. Open a project and select a printer with at least two physical spools. Set their actual colors in **Colors & tools**.
2. Click **+ ColorMix** beside **Loaded filament**. Choose two or three spools. For a layer blend enter relative weights, such as 2 and 1 for a two-thirds blend. A height gradient places the selected colors at evenly spaced heights in the order shown.
3. Click **Apply**. Use the V buttons or mapping dropdowns for whole tools or select **Clicked area only**, click the original model, then click a V button. Auto-match considers virtual colors alongside real spools. Each Apply is one undo step.
4. Save a mapped 3MF. Open it as a project in a ColorMix-capable PrusaSlicer and check the profile, nozzle diameters and sliced layer preview. The mapper reuses existing nozzle diameters, repeating the first for extra slots, or uses 0.4 mm when missing. Studio conversions without a target use 0.4 mm placeholders.

Recipes belong to the open plate and saved project. V1 is T9 on eight physical slots or T37 on 36. The combined limit is 255 destinations. Changing physical spool colors updates the destination previews. Recipes refer directly to physical slots, independently of source dropdowns. Use **Edit ColorMix** to change the inputs. To remove a recipe select the last one and click **Remove last**. Removing it clears its whole-tool assignments and returns individual parts to their defaults.

### Auto-match modes

Changing the mode in **Color mapping** immediately restores the active plate's opening source colors, clears custom recipes and part overrides, and runs the selected match using the current printer spools. **Undo** restores the previous mode and edits together. If matching fails, the previous settings remain intact. Press **Auto-match** to rerun the current mode with your current source colors. The mode applies to both physical and virtual source tools, including files without any ColorMix recipes.

- **Physical colors only** assigns the nearest loaded spool to each source. Several sources can share a spool. This removes virtual recipes and resets virtual part overrides after confirmation if needed.
- **Virtual only when needed** (default) accepts a loaded color within 2 CIEDE2000 units. Otherwise it uses a blend only when it beats the nearest spool. Matching colors can share a blend.
- **All virtual colors** maps every source to a blend, including colors already on the printer. Use at least two different spool colors. This can shift exact colors, particularly black and white.

**Reset mapping** restores the active plate’s opening source colors, assignments and imported recipes using the current printer and spool colors. It clears custom blends and part overrides. The selected mode stays in place. Use **Undo** to recover the previous mapping in one step.

Auto-match considers imported blends first, then other source colors in tool order. The virtual modes retain custom recipes and part overrides. Each match is one undo step. Review approximations in **Edit ColorMix** before saving. The mapper reads and writes PrusaSlicer FullSpectrum version 1.

The mapper compares two- and three-spool blends using CIEDE2000 color difference. An eight-slot printer uses 5% steps. Larger palettes use coarser steps for triples. Matching keeps the existing mix if no candidate improves it. Previews and export colors use the [Prusa FDM Mixer](https://github.com/prusa3d/prusa-fdm-mixer) (MIT, bundled with C++11 compatibility changes). The Blended view represents a gradient with one height-averaged color. Actual prints can vary with filament, layer height and lighting.

## Inspect ColorMix layers

Use the **Preview** menu below the previews. Assign a virtual tool with **+ ColorMix** or use **Auto-match** with virtual colors enabled. A tool assigned to one physical spool retains that filament throughout the height.

| Mode | What to look for |
| --- | --- |
| Blended | The original FDM Mixer prediction. Use it for quick color matching. |
| Physical layers | Each layer shows one component spool per virtual tool. Zoom in to avoid display aliasing. |
| Realistic | Distant layers approach the predicted blend. Zoom in to see individual bands, with contrast estimated from surface angle, layer height and the available filament optics. |

**Realistic** opens with **Up → Auto – Print simulation**. Opening a project or switching plates restores print simulation. You can also use these directions in **Physical layers**. **Blended** has no individual layers, so its direction controls are inactive.

| Up setting | What the mapped pane shows |
| --- | --- |
| Auto – Best appearance | Compares X, Y and Z in a small fixed front view. Favors colors close to the intended blend with fewer extra stripes across the surface. Ties favor Z. |
| Auto – Print simulation | Stacks layers along printer Z at the project's regular layer height. When the file provides no height, replace the 0.15 mm estimate with your slicer value. |
| X, Y or Z | Forces a direction for comparison. Z follows the current print orientation. |

Best appearance and the manual axes share a separate **Layer** setting that starts at **10 mm** to exaggerate bands for inspection. Print simulation keeps a separate height. Changing modes restores the corresponding value. Rotating or zooming the camera keeps the chosen axis. Changing a mapping, recipe, layer height or layered preview mode can change the automatic choice.

Best appearance estimates visual quality from one view. It can still show stripes. Print simulation does not reproduce a slicer's toolpaths, variable layers or special first layer. Neither option rotates the saved geometry or changes print settings. Check the sliced result in PrusaSlicer. After saving, the app returns to **Review & save** and the status line gives layer-height guidance.

Point at a feature in either pane and scroll to zoom, up to 160×. Shift-drag to pan and drag to orbit. The original and mapped views share a camera. Selecting a visible stripe selects the assigned virtual tool. Changing a preview setting leaves the project, assignments, Auto-match weights, undo history and exported file unchanged. Set the actual print orientation and layer height in PrusaSlicer.

The layer sequence is an estimate. For fixed recipes the simulator tracks each spool's share and selects the spool furthest behind its target. It repeats the first complete cycle or a maximum of 4,096 layers. Gradients transition between neighboring stops over the model height or recipe height bounds, using up to 16,384 height samples. **Use filament optics** lets Realistic use the profile’s opacity and transmission hints. Without those hints the simulation uses a generic contrast estimate. The renderer does not simulate toolpaths, infill, variable layer heights, separate first layers or exact light scattering. Check the sliced preview for the actual tool order.

## Restore the author’s colors

For a PrusaSlicer project, **File colors** shows both color lists from `Metadata/Slic3r_PE.config`. For each tool, Original uses `extruder_colour` first and falls back to `filament_colour` if the display color is missing or invalid. Empty entries keep their tool numbers. The table includes unused colors and identifies references from objects, parts, triangle paint, settings and ColorMix. Only referenced source tools require mapping. ColorMix inputs are configured through their recipes.

For printable parts, explicit `slic3rpe:mmu_segmentation` paint in `3D/3dmodel.model` overrides the volume assignment in `Metadata/Slic3r_PE_model.config`. Unpainted regions inherit the volume tool or the object tool. A zero assignment inherits its parent.

The file palette stays available after manual edits. In **Color mapping**, click **Use author colors** to restore those colors for the current plate. Hover over a source name to see the file value. A single Undo reverses the entire restore. The button is disabled if none of the current sources have a recorded color. Missing file colors keep their current values.

For one source, open **Colors & tools**, click **Use original** beside the source, then **Apply**. The swatch on the button shows the color in the file. If no color was recorded, **Reset** returns that source to Unknown.

Restoring colors updates Original and preserves loaded spools, tool assignments and part overrides. Use **Auto-match** separately if you want to recalculate assignments. A previously mapped export only contains the palette saved in that file. Open the original project to recover earlier colors.

## Choose a target printer for the mapped 3MF

1. Before or after opening a project, click the printer card at the top of the right-hand tool panel. The picker scrolls to the current printer and marks it with an orange border and a check. Unrecognized printers use a generic icon. If only the model is recognized, choose the nozzle before applying a replacement. Profiles created with older versions start with **Keep original**.
2. Search for a printer such as **INDX**, choose its photo, check the nozzle variant and click **Use printer**. HF indicates high flow. If the physical slot count changes, confirm creation of a separate rack copied from the active colors. Check the loaded spools and remap any cleared assignments. Undo restores the previous rack and mappings.
3. Save the mapped project. Open it as a project in PrusaSlicer. Check the machine, nozzle, print and material profiles, custom commands, bed placement and sliced preview before printing.

The picker bundles 35 printer choices and 61 presets. [Image and profile sources](../resources/targets/Sources.md) are included. The larger Colors & tools list also includes feeders and capacity presets that have no matching machine profile here. **Use printer** saves the exact printer and nozzle variant with the active profile. The app restores them on startup, profile changes and subsequent project loads. To keep two nozzle sizes for one printer, use **Colors & tools → Save as** to copy the profile, apply it, then choose a different nozzle using the printer card. The original profile keeps its selection.

**Keep original** clears the saved target for the active profile. That profile follows each file’s embedded printer and keeps its filament colors. A missing or incompatible preset also falls back to this behavior. Undo and redo update the saved selection.

Selecting a target replaces known machine options in Metadata/Slic3r_PE.config, including the printer settings ID, model, variant, nozzle diameters, bed shape and machine G-code. The app preserves mapped colors and retains unrelated print and material options, which can be incompatible with a different machine. It does not move or scale models or install presets in PrusaSlicer. A customized profile may be shown as modified.

## Printer profiles

In **Printer**, use the **Profile** dropdown below the printer photo to switch saved profiles before or after opening a 3MF. Each entry shows its slot count. Switching restores the target printer, nozzle and loaded colors. Existing assignments keep their slot numbers where possible. The app warns before clearing incompatible assignments or ColorMix recipes. Cancel keeps the current profile. Undo and redo include profile switches. Use **Manage** next to the dropdown for these actions.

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

### Filament catalogs and offline use

1. Select the printer profile, then choose **Filaments…** beside **Loaded filament**. You can configure the rack before opening a project.
2. Select a physical tool. Enter the manufacturer, product, material, color name, opacity, finish and transmission distance in millimeters as needed. All details are optional. Leave transmission at **Unknown** if you have no measurement.
3. To look up a spool, choose [OpenPrintTag](https://github.com/prusa3d/prusa-fdm-mixer/blob/main/data/filament-library-openprinttag.json) or [HueForge](https://github.com/prusa3d/prusa-fdm-mixer/blob/main/data/filament-library-hueforge.json). Click **Check for updates** once for each catalog you want. This downloads the selected JSON from Prusa's FDM Mixer repository and installs it locally if its sync timestamp is newer. Check the UTC date and record count in the dialog.
4. Type a few search terms in any order. The list shows up to 200 matches. Double-click a result or click **Use for selected tool** to replace the draft color and details for that slot. HueForge supplies transmission distances where available. Check any inferred product and opacity values before saving.
5. Switch tools to continue editing. **Clear details and keep color** resets the optional fields and enables Auto-match for the slot. **Apply** saves the rack as one undoable edit. **Cancel** discards rack edits. Catalog downloads are independent of these edits.

**Open JSON** shows the exact installed snapshot in a read-only window with its local path. It is disabled until the selected catalog loads successfully.

For a manual update, click **Source website** to open the selected JSON on GitHub. Download the raw file, then click **Import JSON…** with the same source selected. This also works when carrying the file to an offline computer. The app validates the source, format, count, unique identifiers, colors and transmission distances before replacing a local snapshot. Older or malformed files leave a working copy intact.

Catalogs are stored in the application's local data folder. Searches run locally. The updater sends no profile or model data. A catalog refresh leaves saved tool details unchanged. To refresh one spool, select the updated entry again and apply it. Editing a swatch directly overrides the color while retaining the descriptive fields.

**Include in Auto-match** controls new automatic assignments, including new blends and matching after a mode change. It does not remove existing assignments, manual recipes or part overrides. You can still use a reserved spool manually. Run Auto-match after editing and check the mapped model. The mixer continues to predict from color and ratio. Material descriptions do not enforce print compatibility or change slicer temperatures.

### Experimental filament optics

Choose **Color mapping → ••• → Use filament optics (experimental)** to switch estimates for this session. Open **ColorMix** to see the nominal height used when optical data is active. Toggling recomputes swatches without changing assignments. Run **Auto-match** to search for new recipes. Use Undo to restore the assignments.

- The mapper reads `layer_height` in millimeters from PrusaSlicer settings or Bambu Studio / OrcaSlicer project JSON. It uses 0.15 mm when no valid value is available. It ignores first-layer and variable-height overrides. When converting projects, verify that the slicer uses the same height.
- Enter **Opacity** and **Transmission distance** in **Filaments…** for the physical spools you loaded. If neither is available, the mapper can use optional `filament_opacity` and `filament_transmission_distance` (or `filament_td`) entries for the same tool number and RGB. These are optional hints, absent from many files. INI values follow tool order, separated by commas or semicolons. Studio JSON accepts arrays. Use fractional or percentage opacity and positive distances in millimeters.
- Physical swatches, gradient previews and the actual layer shares in a fixed recipe stay unchanged. The same relative weights drive two- and three-spool candidate scoring, virtual previews and saved blend swatches. Explicit original virtual colors take priority over estimates.
- With no optical data, the standard mixer is used. Equal optical factors cancel after normalization. Two filaments both labeled semi-translucent with no measured distances will therefore blend as before.

**Model assumptions.** For nominal height *h* and transmission distance *d*, opacity contributes *opacity − 0.5* and distance contributes *0.5 − d / (d + 10h)*. The class values are 1 for opaque, 0.35 for semi-translucent and 0 for transparent. Average the available terms, multiply by *0.6 × 0.15 / (h + 0.15)* and add 1. Multiply each physical share by this factor and normalize before calling the Prusa mixer. Missing data gives a factor of 1. These constants are provisional. This model does not simulate individual toolpaths, surface angles or light transport through a printed wall.

### Transfer profiles between computers

1. On the source computer, choose **Manage → Export all profiles** or **Export current profile**. Save the JSON file. You can do this without opening a 3MF.
2. Copy the file to the other computer. Use a version of 3MFColorMixMapper with the same printer presets available.
3. Choose **Manage → Import profiles**, open the JSON file and review the summary. Select **Switch to** to activate the profile that was active at export. Leave it unchecked to keep your local selection.
4. Click **Import**. The app saves the merged profiles automatically. Undo reverses the entire import while the current undo history is available.

The file includes profile names, slot presets and counts, all 36 stored colors and optional filament details per printer (including hidden slots), and the selected printer and nozzle ID. The destination uses its own bundled printer definitions. The catalogs themselves stay local. Older exports without filament details still load. Project files, mappings, ColorMix recipes and other application preferences stay on the original computer.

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

**Paint with any active slot, T1–T36.** Choose **Clicked area only**, click a region in **Original**, then choose its spool. Scroll down the spool panel for higher numbers. Whole-tool dropdowns and Auto-match also use the full rack. The connected-region and linked-copy rules still apply.

For triangle assignments above T16, use a slicer supporting **Prusa MM painting version 2**, such as PrusaSlicer 2.9.8. Older readers can reject these files or show incorrect colors. A large profile alone does not force the new encoding. Reassign every painted region to T1–T16 and save again for version 1 paint. This concerns the triangle data only. Configure an appropriate printer and check the sliced preview before printing.

The importer reads earlier Mapper T17/T18 codes in unversioned and version 1 projects. Studio paint_color uses a different extension and is converted before preview. See the [PrusaSlicer 2.9.8 triangle codec](https://github.com/prusa3d/PrusaSlicer/blob/version_2.9.8/src/libslic3r/TriangleSelector.cpp) and [3MF version handling](https://github.com/prusa3d/PrusaSlicer/blob/version_2.9.8/src/libslic3r/Format/3mf.cpp).

The presets in **Colors & tools** configure the number of slots. Use the printer card separately to set the machine profile for export.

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

Conversion is limited to millimeter meshes, at most six million input triangles and twelve million expanded preview faces and 32 MiB per Studio configuration file. Remove negative volumes, modifiers, support-only volumes and non-printable objects first. The converter rejects missing references, unsupported part types and malformed paint. Proprietary process settings, supports, seam data, purge settings, plate layouts, thumbnails and machine scripts do not transfer. Generic texture and material resources are not converted. This is a geometry and color conversion, not a print-ready machine setup.

## Working with multiple plates

For Bambu Studio and OrcaSlicer projects, keep the original Metadata/model_settings.config with its plate and model_instance records. The picker displays each occupied plate number, optional name, and instance count. Empty plates are skipped. A single occupied plate opens directly. The application uses object IDs and zero-based instance numbers to separate repeated copies of a model. Ambiguous duplicate assignments or missing selected instances are rejected.

The gallery loads thumbnails in the background. It uses an embedded plate image when available and renders the plate in its original colors when that image is missing or unreadable. Large meshes may take longer. If a preview is unavailable, you can still choose the plate. Double-click a thumbnail or select it and click **Open plate**. The gallery shows the source project, so review edits in the main mapped preview.

- **Switch** with the plate menu beside the filename. Only the selected build instances contribute geometry, tool assignments and paint to the previews and saved project. External mesh files are read as needed.
- **Edit** each plate separately. Source color corrections, dropdown choices and individual part edits are retained in memory while you switch within the same open file. Undo and redo start fresh after each switch. Printer profiles remain shared. If you change the loaded colors or profile, review the restored tool numbers and use Auto-match to recompute them.
- **Save** each plate you want to keep before opening another project or quitting. For example, plate 4 of Kit.3mf defaults to Kit_plate4_mapped.3mf. The result is a standalone PrusaSlicer project. The original multi-plate file is unchanged.
- **Check placement** in PrusaSlicer. To remove workspace offsets, the importer centers off-bed axes on the source printable area's bounding box. If the bed outline is unavailable, it places the lower XY corner of the group at (5, 5) mm. These translations leave relative spacing, rotation, scale and height unchanged. The destination bed can differ from the source bed.

## Studio controls

The floating toolbar selects orbit or pan, zooms in, toggles enlarged previews and resets the camera. Both views always move together. The **Color mapping** panel pairs each 3MF color with its printer tool. Scroll down for additional sources. Use the dropdown for a direct assignment, or click the source name and then a spool in **All matching parts** mode. Click the round swatch in the Source column to open the color picker. Click the number or name to select the source for mapping. Names are approximate. Hover over a pencil to see the exact color code. Matching and export use the exact colors. The count tracks whole-tool mappings. Part overrides remain independent.

In **Map colors**, click a spool to assign a pending selection or highlight a printer tool. Click the pencil on the spool to edit its loaded filament color. Click **Colors & tools** on the toolbar to edit profiles. The spool image is embedded in the executable by Qt's resource compiler. Keep the images and Studio.qrc in the resources directory when building.

## Open a project

Click **Open**, press Command-O on macOS or Ctrl-O on Windows/Linux, or drop one local .3mf file onto the window. The Open and Save As pickers remember their folders separately. Use the macOS sidebar for iCloud Drive or the Windows navigation pane for synced folders. Linux uses the configured Qt platform theme or the session's XDG desktop portal. Install a file chooser backend for your desktop if needed. Qt provides a fallback when native integration is unavailable. Your desktop determines whether unrelated files are hidden or disabled. Canceling or failing to load a file leaves the current project and history intact.

Loading runs in the background. The bar estimates progress through file checks, decompression, mesh parsing and assembly. Click **Cancel loading** or press **Esc** to keep the previous project. Once the new project takes over, cancellation is disabled and the bar stays at 99% while the first full-resolution frame renders. It reaches 100% after both panes have been painted. If the mesh cannot be previewed, both panes display the preview notice instead.

## Remap and save

After accepting **Save As**, follow the progress bar at the bottom of the window. It shows copying, tool remapping, compression, verification and writing. **Cancel save** or **Esc** requests cancellation before the final file replacement. Compression may need to finish first. Your mappings and undo history remain available. The bar stays at 100% briefly after a successful open or save.

## More sources than printer tools

The source rows scroll vertically, independently of the active printer tools. The list includes referenced source numbers, even when there are gaps. Sources within the printer count start on their matching printer positions. Higher source numbers start on the nearest known spool color. If the source color is missing, use its dropdown or click the surface and choose a printer tool. Every source needs a destination.

When there are enough eligible tools, **Auto-match** selects distinct tools. Otherwise it assigns each source to its nearest available spool in Oklab space. Several sources can share a tool. Manually adjust the dropdowns to keep important color boundaries distinct. The preview shows the resulting colors. Undo reverses the entire Auto-match in one step.

**Save mapped 3MF** opens the system file picker with an editable name ending in `_mapped.3mf`. Check shared destinations, plate selection and printer guidance in **Review** before saving. The original is protected. The active printer colors and supported tool assignments are updated. Select your printer profile and check the sliced preview, since this does not convert the source printer profile or custom G-code.

## Compare before saving

Open test/data/Rocket.3mf to try a four-color painted mesh, or test/data/ColorBars.3mf to try all eight tools. Both are preview fixtures with minimal settings. The rocket uses overlapping shapes and is intended for display testing.

The left view uses the source swatches, including any corrections you make. The right view uses your current dropdowns and printer colors. Both update immediately. Auto-match can make the views look identical when you have the same colors loaded in different positions.

- Drag in either pane to orbit both models. Scroll to zoom. The preview uses fewer pixels while moving and restores full detail after a short pause. Picking uses full detail. Shift-drag or right-drag to pan.
- Double-click either pane or click **Reset view** to restore the camera.
- Drag the horizontal divider to resize the views. **Enlarge preview** hides the controls for inspection. **Show tools** restores them.
- Gray indicates an unknown source color or an inherited, unspecified tool when the viewer displays a warning. Material, finish and lighting can affect physical color.

The software renderer uses Qt alone. Studio projects are first normalized to one model. The renderer supports a single .model member with build transforms, component instances, Prusa object and volume assignments, and whole or subdivided painted triangles. The limit is twelve million resulting faces after paint subdivision and component placement. Larger meshes may rotate slowly. A preview warning leaves mapping available for otherwise supported projects. The view shows surfaces before slicing. It does not perform modifier booleans, simulate toolpaths or infer a printer profile's default tool. Confirm the sliced result in PrusaSlicer.


## Change just one part

Choose **All matching parts** to use the usual source mapping. Choose **Clicked area only** before clicking a surface in **Original** to isolate one region. Inspect the turquoise outline from several angles, then click an active spool. The dropdown continues to show the default for the source. Click **Clear selection** to see all colors together.

A region includes same-source triangles sharing complete edges within one mesh volume. The region stops at a different source color, a volume boundary, or a disconnected shell. In a single continuous surface, adjacent same-color features can be connected. A seam or an edge split differently on each side can separate them. The highlight shows what will change. A linked mesh used by multiple instances needs independent copies before a local edit.

Local edits take priority over the dropdowns and Auto-match. Switching back to **All matching parts** leaves edits in place. To remove a single edit, select its region again in **Clicked area only** mode and assign the current dropdown tool. **Reset parts** removes all local edits. Local assignments are saved as PrusaSlicer triangle paint. Reopening the mapped file treats that paint as part of its original colors.

Try test/data/Rocket.3mf. Click the nose in **Original** with the option enabled and assign it to tool 6. The fins keep the default for source 3.

## Undo and redo assignments

**Undo** (Command-Z on macOS) and **Redo** (Shift-Command-Z) follow the order of your edits. Each source or printer swatch change, whole-tool assignment, dropdown change, individual part assignment, and Reset parts action counts as one step. **Auto-match** also counts as one step, even if all rows change. Redo restores the exact tool choices made by Auto-match.

Part overrides stay in place when you change source assignments. Undoing the first override on a part returns it to the current source dropdown. Undoing a printer color change also restores the saved rack and dropdown swatches. Source colors belong to the open project. Editing a swatch leaves the assignments intact until you explicitly match or remap. Camera changes and selections are independent of history. An unchanged assignment preserves the redo list. A new color or mapping edit after Undo clears that list. Saving keeps history available in the current window. Opening a project starts a fresh history.

## Map by clicking the model

1. Click a painted surface in **Original**. All surfaces using its source tool are highlighted. In enlarged view, click **Show tools**.
2. Click an active spool in the printer rack. This updates the source dropdown and the mapped preview. Other sources already using that printer tool keep their assignments.
3. Repeat for another source, then choose **Save mapped 3MF**.

Press Escape or click the background to cancel. In **All matching parts** mode, selecting a source row also prepares a spool assignment. In **Clicked area only** mode, a row highlights the source and you must pick the individual region in **Original** to assign it. Dropdowns always set the whole-tool default.

## Select tools in the previews

Click a numbered source button or a surface in Original to isolate that source. With no pending assignment, click a printer spool to select every source assigned to that destination. Clicking a surface in Mapped also selects its printer tool. Orange borders mark the selection and its linked assignments. Both previews retain the selected surfaces in color while dimming other surfaces. Rotate the model to see hidden faces.

Click empty space, press Escape, click Clear selection or click the selected button again to clear. Unassigned surfaces have no explicit tool to select. Selection affects the preview only.

## Wavefront OBJ import

Choose a polygon mesh export. Use relative paths and keep the material libraries and images inside the OBJ folder or its subfolders. The importer resolves `mtllib` relative to the OBJ and `map_Kd` relative to the MTL. Absolute paths, URLs and links outside the model folder are skipped. Reopen the OBJ after editing a companion file to refresh the preview and export.

### Confirm the physical size

After reading the OBJ, the mapper measures the vertices used by faces across all objects and groups. The **Import OBJ** dialog shows the overall X, Y and Z spans in millimeters in the original orientation. No axes are swapped. Choose millimeters, centimeters, meters, inches or feet as the source units.

The first supported unit comment, such as `# Units: mm` or `# File units = inches`, takes priority. Without a recognized comment the mapper suggests meters for models whose longest side is at most one coordinate unit and millimeters for larger models. This is a size estimate. Check it against a known measurement, especially for small parts and inch-based exports.

1. Confirm **Source units** first. Changing this selection resets any custom dimensions.
2. Type the desired length into any nonzero axis and press Tab. The other two axes and scale percentage update together. A flat axis stays at zero.
3. Select **Import OBJ**. The mapper applies one multiplier to every part about the original origin, preserving proportions and relative placement. The exported 3MF uses these scaled coordinates in millimeters. The OBJ stays unchanged.

For example, a bottle spanning 0.15 units along Y initially shows 150 mm when meters are suggested. Entering 120 mm for Y scales every axis to 80% of that size. **Reset** restores the suggested units and size. **Cancel** keeps the previous project open.

### Geometry and colors

The importer reads positions, texture coordinates and polygon faces, including positive and negative indices, quads and simple concave polygons. Object and group boundaries make separate parts. Material changes within a part become face assignments. Export material libraries and vertex colors before the faces that use them. For ZBrush, place the mask/color blocks after the vertices and before the faces.

For each face the importer uses the first available color source in this order.

1. A PNG, JPEG or BMP diffuse map with UVs on all three corners. Each triangle gets three interior samples tinted by the material's RGB `Kd`. Supported map options are `-s`, `-o` and `-clamp`.
2. Vertex RGB after XYZ (0–1 or 0–255) or ZBrush `#MRGB`. A trailing alpha value and the ZBrush mask are ignored.
3. The active `usemtl` material's `Kd` triplet. Named flat materials stay independently assignable even when they have the same color.
4. An editable suggestion for missing colors. **File colors** shows a dash for an unknown author color. Check MTL names, relative paths and image availability if you see unexpected suggestions.

Mixed corners use four painted regions per triangle. Fine texture features can disappear on large faces. Subdivide the surface before export for finer detail. Up to 255 source slots are available. Named materials take priority and excess sampled colors are grouped into RGB cells and averaged. Reduce the material count if named materials alone exhaust the available slots.

The importer accepts up to six million triangles, nine million vertices, twelve million expanded preview faces, 1,024 corners per polygon and 32 million decoded texture pixels in total. The resulting Prusa project contains printable geometry and mapped colors. Shading normals, smoothing groups, transparency, reflectivity, UV maps, source images, lines, curves and rendering effects are not exported. Choose the target printer, nozzle and filament profile in the mapper and verify them in PrusaSlicer.

## Moving a project to a different printer

Select a target printer and nozzle before saving. When the printer model or
bed changes, the mapper centers the entire layout on the target bed at export.
Parts keep their spacing, rotation, scale and Z coordinates. A project already
marked for that printer is also repositioned if the layout is outside the bed.
Keep the original printer to retain the file's placement. Automatic placement
requires a readable 3D preview.

For a multi-tool target with an enabled wipe tower, the mapper reserves space
on the right or at the back using the configured width, brim and an estimated
60 mm depth. A relocated tower has zero rotation. If the group and tower cannot
fit in separate rectangles, rearrange the source before exporting. This check
does not simulate tool paths, supports, brims around the model or printer
exclusion zones. Review the final bed layout and tower depth in PrusaSlicer.

### Wipe Tower

In **Step 1 → Printer profile**, choose **Wipe Tower** below the profile
selector. Each profile remembers its setting across restarts, duplication
and JSON transfers. Profiles saved before this option default to **Automatic**.

| Option | Result in the saved project |
| --- | --- |
| Automatic | Off for INDX and single-tool targets. On for XL and shared-nozzle multi-material targets. Other targets and **Keep original printer** retain the source setting. |
| Enabled | Request a tower even if the source had none. The mapper reserves space when it knows the bed and model dimensions. |
| Disabled | Set the tower off and omit its space from automatic bed placement. |

Automatic uses the target printer selected in the printer picker. A rack's
name or slot count alone does not select a printer. For example, choose the
CORE One INDX 8T nozzle preset to override an XL project's tower automatically.
With no target and no original tower setting, Automatic leaves the choice
to the slicer. PrusaSlicer determines whether a particular slice needs the tower.

## Matching the print orientation and reducing stripes

On OBJ import, **Y is up** rotates the model a quarter turn around X and puts
its lowest point on the bed. Both previews and the exported mesh use this
orientation. The checkbox is suggested for solids more than 1.5 times as
long in Y as either other dimension. Clear it for a long part already on its
base. The input dimensions stay in OBJ order. The summary shows print height.

Choose **Reduce banding** in the Auto-match list. Changing modes resets the
plate and rematches it. Undo restores the previous assignments. This mode
compares the closest spool with two-spool recipes, charging extra for visible
contrast between layers. A solid can win even when a blend is a closer
average color. Imported recipes and intentional gradients can still be reused.
Expect some loss of color accuracy with widely separated filament colors.

For an upright bottle use **Physical layers**, **Up Z** and the regular layer
height from the slicer. Zoom in to inspect individual bands. At low zoom
several layers can contribute to one pixel. This is a surface estimate.
First-layer offsets, variable layer heights, seam paths and the slicer's
exact tool scheduling can differ. The preview height never changes print
settings. Check the sliced tool view before printing.

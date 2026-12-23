# 3MFColorMixMapper • 3MF color tests

Open the files in the updated mapper. These files are for import tests, not printing. In particular, the Cura platform is a representation of a printer bed. Do not run the calibration files as print jobs. Use a separate output path and review any converted file with your actual printer and nozzle settings before slicing.

## Start with the four comparison files

These are original format fixtures made for this patch. They contain the minimum data needed to test the mapper, not complete native slicer projects. The four pillars increase in height from left to right. Their side colors should be red-orange (#E64830), teal (#10A995), yellow (#F6BC26) and violet (#6242D2).

| Input | Expected result |
| --- | --- |
| Compare-Standard.3mf | Two base materials and two color group entries. Each top face uses the next color, cycling back to red-orange. |
| Compare-Studio.3mf | Bambu-style JSON and XML. Filament colors win over the white extruder list. Painted tops match the standard file. |
| Compare-Orca.3mf | Orca-style metadata using the same JSON palette and painted tops. |
| Compare-Cura.3mf | Four numbered Cura positions reference four embedded material files. Each top matches its sides. |

Choose **File colors** to compare the imported values. Click a source and select a different spool. Try **Part only** on one pillar, then **Undo** and **Redo**. Save a mapped copy, reopen it and compare its Original view to the previous Mapped preview.

## Published examples

The seven files below were copied unchanged from their respective repositories. The links point to the original source paths. Repository licenses are included in the Licenses folder. All rights and attribution remain with the original contributors.

| Source and file | What to check |
| --- | --- |
| [Prusa Research • fdm_roundtrip1.3mf](https://github.com/prusa3d/PrusaSlicer/blob/master/src/slic3r-shared/test/data/fdm_roundtrip1.3mf) | Five tools with distinct extruder display colors despite identical filament colors. Includes triangle painting. |
| [Bambu Lab • pa_pattern.3mf](https://github.com/bambulab/BambuStudio/blob/master/resources/calib/pressure_advance/pa_pattern.3mf) | A single green tool (#00AE42), with a separate component model. |
| [OrcaSlicer • OrcaBadge.3mf](https://github.com/SoftFever/OrcaSlicer/blob/main/resources/handy_models/OrcaBadge.3mf) | Four tool assignments, empty project palette. Assign destinations manually or enter colors before auto-matching. |
| [UltiMaker • weedo_x40.3mf](https://github.com/Ultimaker/Cura/blob/main/resources/meshes/weedo_x40.3mf) | Cura printer bed model. Extruder 0 becomes T1, with no embedded RGB value. |
| [3MF Consortium • multiple_cylinders.3mf](https://github.com/3MFConsortium/3mf-samples/blob/master/examples/core/multiple_cylinders.3mf) | One silver base material (#C0C0C0) used across instances. |
| [3MF Consortium • pyramid_vertexcolor.3mf](https://github.com/3MFConsortium/3mf-samples/blob/master/examples/material/pyramid_vertexcolor.3mf) | Four vertex colors approximated with 16 painted regions across four triangles. |
| [3MF Consortium • dodeca_chain_loop_color.3mf](https://github.com/3MFConsortium/3mf-samples/blob/master/examples/material/dodeca_chain_loop_color.3mf) | Nine source colors. Try mapping to eight physical spools. Dodeca Chain Loop by Emmett Lalish, colored by netfabb Professional, Creative Commons Attribution-ShareAlike per embedded metadata. [Original design](https://www.thingiverse.com/thing:31925). |

See the embedded model metadata for additional credits. The comparison files may be freely used for testing.

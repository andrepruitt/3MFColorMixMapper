# App Store Connect draft

| Field | Suggested entry |
| --- | --- |
| Platform | macOS |
| Name | 3MFColorMixMapper |
| Subtitle | Multicolor 3D Printing |
| SKU | SCM-3MF-001 |
| Primary category | Graphics & Design |
| Bundle ID | com.saltcitysoftware.3MFColorMixMapper |
| Keywords | 3mf,obj,filament,printer,color,mapping,mesh,3d printing,preview,material |
| Support URL | https://andrepruitt.github.io/3MFColorMixMapper/store/ |
| Privacy policy URL | https://andrepruitt.github.io/3MFColorMixMapper/store/privacy.html |

Confirm availability, ownership, legal seller name and live URLs before use.

## Description

Match a multicolor 3D model to the filament already in your printer. Compare the original and mapped surfaces side by side, then save a separate 3MF project for PrusaSlicer.

- Open multicolor 3MF projects and Wavefront OBJ models.
- Choose a plate from supported Bambu Studio and OrcaSlicer projects.
- Save printer profiles with filament colors and optical properties.
- Match automatically or click a surface to change one connected area.
- Explore virtual filament blends and inspect the estimated layer sequence.
- Undo individual edits and keep the original file.

Preview colors are estimates. Check materials, orientation, printer settings and actual sliced toolpaths in your slicer before printing. No printer connection or sign-in is required.

## Review notes

Choose Help → Open color sample. This local example has five towers and three source colors. Choose a printer and adjust loaded colors. Select Auto-match and compare the two panes. Choose Clicked area only, select an outside tower in Original and click a spool. Its matching tower should keep its assignment. Choose Review & save and save a copy to a writable folder.

The app may ask to access a destination folder for safe temporary writes, or an OBJ folder for external materials and textures. Saving permission is optional. Remove saved permissions through Help. The network client enables user-initiated filament catalog downloads. The sample and remapping work offline. No tester account, physical 3D printer or external slicer is required for the review.

## Release owner checklist

- Supply a monitored support contact, review phone and email, actual copyright owner, territories, price, primary language and age-rating answers.
- Verify the live privacy policy and complete App Privacy for the actual code and SDK versions. Review encryption/export questions based on the shipped Qt network stack. Do not assume an exemption.
- Test the signed build through TestFlight. Review screenshots for private filenames and third-party artwork. Choose your release timing in App Store Connect.

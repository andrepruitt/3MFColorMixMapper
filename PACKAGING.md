# 3MFColorMixMapper portable distributions

Build on each target OS with CMake 3.24 or later, a C++ compiler, shared Qt 5 or Qt 6 with Widgets and XML, and libzip. Use the same architecture for all dependencies. Use a clean build directory when changing Qt installations or architectures. Find the package in `build-dist/dist`. On Windows and Linux, extract the complete archive before launching the application.

| Platform | Archive | Installation or launch |
| --- | --- | --- |
| macOS | 3MFColorMixMapper-1.2-macOS-*.dmg | Drag 3MFColorMixMapper.app to Applications |
| Windows | 3MFColorMixMapper-1.2-Windows-*.zip | Run 3MFColorMixMapper.exe |
| Linux | 3MFColorMixMapper-1.2-Linux-*.tar.gz | Run ./3MFColorMixMapper from the extracted folder |

## Test all three packages without publishing

Once this workflow is on the default branch, open **Actions → Build and publish 3MFColorMixMapper → Run workflow**. Choose the branch to test and click **Run workflow**. From a local checkout you can also run

```sh
gh workflow run release.yml --ref main
```

Open the **Test packages** run and download **package-macOS**, **package-Windows** and **package-Linux** from **Artifacts**. Each download contains the corresponding distribution package. The artifacts are retained for seven days. The test version is `0.0.<workflow run number>` so it is easy to distinguish from a release. Manual runs use the same build, tests and package checks as tag builds. They never create a tag or publish a release, even when the selected ref is a tag.

## Publish a GitHub release

Commit the workflow and push it to GitHub before tagging. Check that GitHub Actions is enabled and that repository policy allows the workflow to use its built-in token to publish releases. No personal access token is needed.

From the commit you want to release, choose an unused numeric tag. For example,

```sh
git tag -a v1.2.3 -m "3MFColorMixMapper 1.2.3"
git push origin v1.2.3
```

The workflow runs on creation of a tag matching `vMAJOR.MINOR` or `vMAJOR.MINOR.PATCH`. Tag updates, deletions and ordinary branch pushes do not publish. Use only stable numeric versions. The tag supplies `MAPPER_RELEASE_VERSION` to CMake for About, bundle metadata and package names. Untagged local builds retain the default in CMakeLists.txt.

Follow the run in **Actions → Build and publish 3MFColorMixMapper**. Each native runner packages the tagged source, runs the project round-trip test and checks the archive. The release job waits for all three. It publishes one **Releases** entry with generated notes, a macOS Apple silicon DMG (ad-hoc signed, not notarized), an unsigned Windows x64 ZIP, a Linux x86-64 tarball built on Ubuntu 24.04 and `SHA256SUMS.txt`.

For a transient failure, rerun the failed jobs in Actions while the build artifacts are available (seven days). For a source change, push the fix and create a new version tag. Existing releases are never overwritten. To verify all downloaded files together, run `shasum -a 256 -c SHA256SUMS.txt` from the folder containing all four assets.

## Ordinary builds

A Release build now creates the package automatically. With the dependencies already configured, run

```sh
cmake -S . -B build-dist -DCMAKE_BUILD_TYPE=Release
cmake --build build-dist --config Release --parallel
```

The configure output shows the package path. Other configurations skip automatic packaging. An unchanged build reuses the package. Delete the package and build again to refresh bundled libraries after an external dependency update. If an older build directory cached INDX_PORTABLE=OFF, configure once with `-DINDX_PORTABLE=ON`.

## macOS with Homebrew

Run from the project directory with the Xcode command line tools installed.

```sh
brew install qt libzip cmake pkg-config
cmake -S . -B build-dist -UINDX_QT_DEPLOY_TOOL -DBUILD_TESTING=OFF \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix libzip)" \
  -DLIBZIP_ROOT="$(brew --prefix libzip)"
cmake --build build-dist --config Release --parallel
```

Open the disk image with `open build-dist/dist/3MFColorMixMapper-*-macOS-*.dmg` if there is only one matching file. Drag **3MFColorMixMapper.app** onto **Applications** in the mounted volume, eject the volume and launch the installed copy from Applications. CPack creates the shortcut automatically. Old tarballs from earlier builds can be ignored.

Check the configure output for **Using macdeployqt** before building. The command clears the previous deployment-tool override without deleting the build directory. CMake searches the active Qt kit, Homebrew and PATH. For Homebrew Qt 6, check the installed tools with `brew list qtbase qttools | grep macdeployqt`. To choose a specific Qt kit, replace `-UINDX_QT_DEPLOY_TOOL` with `-DINDX_QT_DEPLOY_TOOL=/absolute/path/to/macdeployqt`. Use the same Qt major version as the application.

For an existing Qt 5 installation use its prefix and macdeployqt. The staged app contains the Qt frameworks, the Cocoa plugin and non-system dynamic libraries. The packaging step checks for external references and applies an ad-hoc signature. For public distribution, replace the ad-hoc signing step with Developer ID signing before creating the DMG, then notarize and staple the DMG. Apple system frameworks remain on macOS. For Intel and Apple silicon, build each architecture separately unless every dependency supports a universal build. Select a macOS deployment target compatible with Qt and libzip.

## Windows with Visual Studio and vcpkg

Use a Developer PowerShell session. The following example assumes a vcpkg checkout in C:\src\vcpkg. Install the Desktop development with C++ workload including the MSVC redistributable files. The Qt installation must include windeployqt.

```powershell
C:\src\vcpkg\vcpkg.exe install qtbase:x64-windows libzip:x64-windows
cmake -S . -B build-dist -A x64 -DBUILD_TESTING=OFF -DCMAKE_TOOLCHAIN_FILE=C:/src/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build-dist --config Release --parallel
```

Qt 5 users can use qt5-base in place of qtbase. The ZIP includes Qt DLLs and plugins, app-local compiler runtime files and discovered dependencies such as libzip and its compression libraries. Direct3D and Windows system components come from Windows. With a standalone Qt installation set CMAKE_PREFIX_PATH to the Qt kit and INDX_QT_DEPLOY_TOOL to its windeployqt.exe. Use a matching compiler and runtime.

## Linux

Use an older supported build distribution when targeting a range of Linux releases. The package still requires compatible glibc, a desktop environment, system fonts and a working graphics driver. The launcher sets local Qt plugin and library paths. Start the top-level launcher so these paths are applied. Do not move the executable out of its folder.

Example for Debian or Ubuntu with Qt 6

```sh
sudo apt install cmake g++ binutils pkg-config qt6-base-dev qt6-qpa-plugins libzip-dev libgl-dev libopengl-dev libegl-dev
cmake -S . -B build-dist -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-dist --parallel
```

Install the matching Qt Wayland plugins on the build machine to include native Wayland support. Otherwise use X11 or XWayland. The package includes the Qt XCB backend, installed image plugins, libzip, linked compiler runtimes and other discovered shared libraries. Vendor-specific graphics drivers and the system loader remain host components. The existing GPU options still apply.

## Packaging options and release checks

- Portable packaging defaults to ON for native builds with shared Qt and CMake 3.24+ on these three platforms. Configure with `-DINDX_PORTABLE=OFF` to skip deployment tool discovery and use plain installs. For a one-off app build use `cmake --build build-dist --config Release --target 3MFColorMixMapper`.
- INDX_RUNTIME_DIRS accepts a semicolon-separated list of additional library directories, for example `-DINDX_RUNTIME_DIRS=C:/deps/bin`. Use the appropriate Qt deploy tool for your Qt version. INDX_QT_PLUGINS can override the Linux Qt plugins directory.
- To include redistribution notices, pass `-DINDX_NOTICES_DIR=/path/to/notices`. Notices go into `3MFColorMixMapper.app/Contents/Resources/licenses` on macOS and `licenses` on Windows and Linux. Review the licenses and redistribution requirements of the actual Qt, compiler and third-party libraries shipped with your build. No license files are generated automatically.
- Before publishing, install or extract on a clean target machine without the SDK. Open a multicolor 3MF, rotate both previews, remap one part, save and reopen the result. Check the CPU fallback as well. A successful dependency scan cannot verify optional drivers or every dynamically loaded component.

## Application icons

The macOS app bundle and Windows executable embed their native icons.
Linux installs the desktop entry and seven hicolor PNG sizes under `share`.
For the portable Linux archive, keep the extracted directory in its final
location. To add a menu entry, run these commands there with `~/.local/bin`
on your desktop session's PATH. The symlink uses the bundled launcher so
the app can find its libraries.

```sh
mkdir -p ~/.local/bin ~/.local/share/applications ~/.local/share/icons
ln -s "$PWD/3MFColorMixMapper" ~/.local/bin/3MFColorMixMapper
cp share/applications/3MFColorMixMapper.desktop ~/.local/share/applications/
cp -R share/icons/hicolor ~/.local/share/icons/
```

# Mac App Store edition

This is an optional distribution path. Existing tag pushes and manual runs of **Build and publish 3MFColorMixMapper** keep producing their GitHub packages. Store signing is local or via the separate manual **Mac App Store** workflow. Neither check nor sign contacts App Store Connect. No command submits an app for review or publishes a release.

## 1. Check without Apple credentials

Use a separate build tree. Install Xcode, accept its license, select its command-line tools and install the Qt and libzip dependencies from the README. Use CMake 3.24 or newer and Python 3.9 or newer. The following is a Homebrew example. Use a Qt SDK built for App Store distribution and compatible with your licensing terms for actual delivery.

```bash
cd ~/3MFColorMixMapper
brew install cmake qt libzip python
qt="$(brew --prefix qt)"
zip="$(brew --prefix libzip)"
cmake -S . -B build-store -DCMAKE_BUILD_TYPE=Release \
  -DINDX_APP_STORE=ON -DINDX_PORTABLE=ON -DBUILD_TESTING=ON \
  -DCMAKE_PREFIX_PATH="$qt;$zip" -DLIBZIP_ROOT="$zip" \
  -DINDX_QT_DEPLOY_TOOL="$qt/bin/macdeployqt"
cmake --build build-store --parallel
ctest --test-dir build-store -C Release --output-on-failure
python3 -B store/test_package.py
```

For a Qt online installer kit, set `qt` to the kit directory containing bin/macdeployqt. Use matching architectures for Qt, libzip and the app. The optional hosted workflow builds arm64. Use a real Mac for the Metal test. Hosted jobs run the same unit and integration labels as the ordinary release.

The build-tree app is for development. The installed sample and policy are included at staging. To check the complete bundle locally without a distribution identity, use a fresh temporary prefix. Ad-hoc signatures serve only for local UI inspection. This is not a test of Apple provisioning or persistent security scopes.

```bash
stage="$(mktemp -d)"
cmake --install build-store --config Release --prefix "$stage"
codesign --force --deep --sign - "$stage/3MFColorMixMapper.app"
open "$stage/3MFColorMixMapper.app"
```

## 2. Set up Apple and review third-party rights

1. Enroll at [Apple Developer](https://developer.apple.com/programs/enroll/). Use organization enrollment to show the registered legal entity as seller.
2. Register the explicit macOS App ID `com.saltcitysoftware.3MFColorMixMapper` under [Certificates, Identifiers & Profiles](https://developer.apple.com/account/resources/). Match capitalization exactly. If unavailable, update the project and store/package.py together before creating the record.
3. Create an Apple Distribution or Mac App Distribution identity, a Mac Installer Distribution identity and a Mac App Store distribution provisioning profile for that App ID and app certificate. Install both certificates with their private keys in your login Keychain. Save the provisioning file outside the checkout. Use the full names reported below, including the parenthesized team ID.
4. Create the macOS app record in [App Store Connect](https://appstoreconnect.apple.com/) using the same ID. See [listing draft](../store/LISTING.md). Accept outstanding agreements.
5. Review the [Qt redistribution terms](https://www.qt.io/development/open-source-lgpl-obligations) for your license, modules, signing restrictions and delivery channel. Review libzip, its bundled dependencies, the printer settings in resources/targets/profiles.json, database terms, artwork and your project rights. Verify the actual SDK for restricted APIs and privacy manifests. Using macdeployqt's Store option alone cannot establish compliance. Obtain permissions or change dependencies as needed.
6. Put approved license texts and notices in a dedicated folder outside the checkout. Inspect its contents, since everything in that directory ships in the app. The Prusa mixer license is included automatically. The Store build substitutes an original generic printer symbol for vendor photos and keeps the original profile grouping. GitHub builds retain the photos.
7. Check store/PrivacyInfo.xcprivacy and the policy against the exact build, API use and any SDK reports. The supplied declaration assumes local processing, no tracking and optional public catalog requests. Complete Apple's privacy questionnaire separately.

## 3. Build and verify a signed installer

```bash
security find-identity -v -p codesigning
security find-identity -v
export APPLE_TEAM_ID='YOURTEAMID'
export MAS_APP_IDENTITY='Apple Distribution: Your Legal Name (YOURTEAMID)'
export MAS_INSTALLER_IDENTITY='3rd Party Mac Developer Installer: Your Legal Name (YOURTEAMID)'
export MAS_PROFILE="$HOME/Signing/Mapper.provisionprofile"
cmake -S . -B build-store -DINDX_NOTICES_DIR="$HOME/Signing/MapperNotices"
cmake --build build-store --config Release --target AppStorePackage --parallel
ls -lh build-store/store/*.pkg
```

Use the exact certificate names from your Keychain. The packaging tool rejects an empty notices directory, the unversioned fallback, invalid profiles, team mismatches and development profiles. It installs to a temporary directory, uses macdeployqt and the existing dependency checks, embeds the profile, signs libraries and frameworks before the app, compares the signed entitlements and certificate with the profile, runs productbuild and checks the installer signature. Application sandbox, user-selected read/write, app-scoped bookmarks and outbound network access are the only requested capabilities beyond the signed identifiers.

**Versions.** The marketing version uses the Git tag or explicit numeric MAPPER_RELEASE_VERSION. To prepare a new Store version without pushing a GitHub tag, configure with e.g. `-DMAPPER_RELEASE_VERSION=1.7.0`. Check the marketing version against the App Store record. Clear the override with `-U MAPPER_RELEASE_VERSION`.

The local counter starts at 1 in `~/Library/Application Support/com.saltcitysoftware.3MFColorMixMapper/StoreBuilds`. It survives build-directory cleanup. A failed signing attempt can consume a number. Above 9999 the counter uses dotted components. Use a positive integer up to 19998. For multiple Macs or CI, coordinate a single sequence above all prior uploads. Configure once with e.g. `-DMAPPER_BUILD_NUMBER=42` and remove the cached override on the next configure with `-U MAPPER_BUILD_NUMBER`. The counter cannot see Apple or another machine.

## 4. Verify, test and deliver

Use the printed installer path for the exact build. The local verify command checks the installer signature and team. The build target already checks the signed app before packaging.

```bash
pkg="build-store/store/3MFColorMixMapper-1.7.0-42.pkg"
python3 store/package.py verify "$pkg"
```

Use Apple's [Transporter](https://apps.apple.com/us/app/transporter/id1450874784) to deliver the installer, or run the following commands with an authorized team API key. Keep the private key in `~/.appstoreconnect/private_keys/AuthKey_KEYID.p8`, readable only by your account. Check `xcrun altool --help` for your installed Xcode.

```bash
export ASC_KEY_ID='KEYID'
export ASC_ISSUER_ID='YOUR-ISSUER-UUID'
python3 store/package.py validate "$pkg"
# Run only when ready to send this build to App Store Connect.
python3 store/package.py upload "$pkg"
```

Validation sends the package to Apple for checking. Upload validates again before delivery. Use [TestFlight](https://developer.apple.com/testflight/) to test the distributed sandboxed build. Test these paths before submitting.

- Use Help → Open color sample, change one tower and export a copy. Confirm the original is preserved. Open the output in PrusaSlicer.
- Open an OBJ with a separate MTL and texture. Grant its containing folder. Quit, reopen and check the colors. Test denying access, missing textures, and Help → Forget saved folder access. The app remembers at most one OBJ and one output folder. File paths alone never authorize access.
- Test multi-plate projects, drag and drop, iCloud Drive, overwrite, cancel and a read-only folder. Atomic writes can require access to the destination folder. The software does not fall back to truncating an existing file.
- Export printer profiles from the GitHub edition and import into the sandboxed edition. Do not assume they share settings. Test catalog updates both offline and online.
- Check Help → Privacy policy offline, high-DPI icons, Metal and CPU previews, and startup on a Mac without Homebrew or Qt.

## 5. Prepare the website and screenshots

Preview the support pages with `python3 -m http.server 8080 --bind 127.0.0.1 --directory docs/store`. For a repository without an existing site, GitHub Settings → Pages → Deploy from a branch → main → /docs can publish them. This exposes **all** docs. Alternatively host just docs/store on your own website. Verify both live links, support contact and sample download before entering the URLs from the listing draft. No Pages or DNS settings are changed by this patch.

Run `bash store/screenshots.sh` on a Mac with the staged app open. Grant screen recording permission if prompted. Arrange each view and select its window. The script exports six 2880 × 1800 JPEGs under build-store/screenshots. Review the images manually. Use only data and artwork you can publish.

## 6. Optional GitHub Actions path

The workflow appears after merging it into the default branch. Choose Actions → Mac App Store → Run workflow. Start with **check**. This tests the Store build and stages its contents without credentials. It does not test the actual sandbox. The standard release workflow is unchanged.

Signed operations require main. Protect the main branch, review the exact code that will run, and create the **mac-app-store** environment with required reviewers and a main-only deployment rule. Use environment secrets only. Never put private material in Git. Place public, reviewed redistribution notices in store/notices before a signed run. Use the correct approved Qt kit and SDK for distribution. Update the separate Store workflow if your license requires a different kit.

| Environment secret | Value |
| --- | --- |
| APPLE_TEAM_ID | Apple team ID |
| MAS_APP_IDENTITY, MAS_INSTALLER_IDENTITY | Full certificate identity names |
| MAS_P12_BASE64, MAS_P12_PASSWORD | Base64 export of both identities and private keys in a password-protected PKCS#12, and its password |
| MAS_PROFILE_BASE64 | Base64 Mac App Store distribution profile |
| ASC_KEY_ID, ASC_ISSUER_ID, ASC_KEY_BASE64 | Team API key ID, issuer UUID and base64 private key for validate and upload only |

Base64 is encoding, not encryption. On macOS, copy a file to the clipboard using `base64 -i path/to/file | pbcopy`, paste into the protected secret field and clear the clipboard. Use a dedicated key with the minimum access required. Revoke compromised credentials immediately.

By default the build number is the workflow run number plus the optional integer environment variable MAS_BUILD_OFFSET. Set that offset above your previous local uploads, or enter an explicit build number. Start a new dispatch for a fresh number. A retry of the same run keeps its number. **sign** creates a short-lived installer artifact. **validate** signs and checks it with Apple. **upload** signs, validates and delivers it. Download an existing signed artifact and use Transporter to avoid rebuilding the same version. No tag trigger is connected to Store delivery.

## 7. Submit manually

Select the processed, tested build. Add screenshots, privacy information, pricing, availability, export compliance, review contact and notes. Check the [App Review Guidelines](https://developer.apple.com/app-store/review/guidelines/) and [submission instructions](https://developer.apple.com/help/app-store-connect/manage-submissions-to-app-review/submit-an-app/). Add for Review and Submit for Review are separate actions. Select manual release if you want final control over publication.

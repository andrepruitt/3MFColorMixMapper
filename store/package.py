#!/usr/bin/env python3
"""Stage, sign and check the Mac App Store package. Never submit for review."""
import argparse
import datetime
import fcntl
import os
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
NAME = "3MFColorMixMapper"
BUNDLE = "com.saltcitysoftware." + NAME
TEAM_KEY = "com.apple.developer.team-identifier"
APP_KEY = "com.apple.application-identifier"
SANDBOX = "com.apple.security.app-sandbox"
GRANTS = (SANDBOX, "com.apple.security.files.user-selected.read-write",
          "com.apple.security.files.bookmarks.app-scope", "com.apple.security.network.client")


def require(ok, message):
    """Stop before the next signing or upload step on any mismatch."""
    if not ok:
        raise ValueError(message)


def run(*args):
    """Use argument vectors so spaces in certificate names and paths survive."""
    return subprocess.run(args, stdout=subprocess.PIPE, check=True).stdout


def setting(name):
    value = os.environ.get(name, "").strip()
    require(value, "Set " + name + " before packaging.")
    return value


def reserve(folder, requested):
    """Serialize local builds and retain the high-water mark outside the build tree."""
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / "counter.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        path = folder / "counter"
        last = int(path.read_text()) if path.exists() else 0
        require(not requested or re.fullmatch("[1-9][0-9]*", requested), "Invalid build number")
        number = int(requested) if requested else last + 1
        require(last < number <= 19998, f"Build number must be above {last} and at most 19998")
        temporary = folder / "counter.new"
        temporary.write_text(str(number))
        temporary.replace(path)
    # Apple's dotted numeric build format has 4, 2 and 2 digit fields.
    if number <= 9999:
        return str(number)
    rest = number - 9999
    return f"9999.{rest // 100}.{rest % 100}"


def profile_values(profile, team):
    """Reject development, wildcard, expired and wrong-team provisioning profiles."""
    require(re.fullmatch("[A-Z0-9]{10}", team), "Expected a ten-character Apple team ID")
    require(team in profile["TeamIdentifier"], "Wrong provisioning team")
    require(profile["ExpirationDate"] > datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None), "Expired provisioning profile")
    ent = profile["Entitlements"]
    require(not profile.get("ProvisionedDevices") and not profile.get("ProvisionsAllDevices")
            and not ent.get("com.apple.security.get-task-allow") and not ent.get("get-task-allow"),
            "Choose a Mac App Store distribution profile")
    identifier = ent.get(APP_KEY, "")
    require(identifier in [p + "." + BUNDLE for p in profile["ApplicationIdentifierPrefix"]],
            "Profile does not explicitly authorize " + BUNDLE)
    require(ent.get(TEAM_KEY) == team, "Entitlement team mismatch")
    result = {name: True for name in GRANTS}
    result.update({TEAM_KEY: team, APP_KEY: identifier})
    return result


def profile_info(path, team):
    return profile_values(plistlib.loads(run("security", "cms", "-D", "-i", path)), team)


def nested(contents):
    """Sign loose libraries before their enclosing framework directories."""
    paths = []
    for subdir in ("Frameworks", "PlugIns"):
        for path in (contents / subdir).rglob("*"):
            if path.is_symlink():
                continue
            if path.suffix in (".framework", ".dylib", ".bundle", ".so"):
                paths.append(path)
    return sorted(paths, key=lambda p: (-len(p.parts), str(p)))


def check_app(app, team):
    """Validate the final signed contents rather than the source templates."""
    contents = app / "Contents"
    resources = contents / "Resources"
    info = plistlib.loads((contents / "Info.plist").read_bytes())
    require(info["CFBundleIdentifier"] == BUNDLE, "Unexpected bundle ID")
    require(info.get("LSApplicationCategoryType") == "public.app-category.graphics-design",
            "Missing graphics category")
    require(re.fullmatch(r"[0-9]+\.[0-9]+(?:\.[0-9]+)?", info["CFBundleShortVersionString"])
            and info["CFBundleShortVersionString"] not in ("0.0", "0.0.0"), "Invalid release version")
    require(re.fullmatch(r"[1-9]\d{0,3}(?:\.\d{1,2}){0,2}", info["CFBundleVersion"]), "Invalid build")
    for name in ("Mapper.icns", "privacy.html", "PrivacyInfo.xcprivacy", "Review.3mf",
                 "licenses/prusa-fdm-mixer.txt"):
        require((resources / name).is_file(), "Missing " + name)
    require((contents / "PlugIns/platforms/libqcocoa.dylib").is_file(), "Missing Cocoa plugin")
    run("plutil", "-lint", resources / "PrivacyInfo.xcprivacy")
    run("codesign", "--verify", "--deep", "--strict", "--verbose=2", app)
    expected = profile_info(contents / "embedded.provisionprofile", team)
    actual = plistlib.loads(run("codesign", "--display", "--entitlements", ":-", app))
    require(actual == expected, "Unexpected signed entitlements")
    # Compare the actual leaf certificate with those authorized by the profile.
    with tempfile.TemporaryDirectory() as tmp:
        prefix = str(Path(tmp) / "cert")
        run("codesign", "--display", "--extract-certificates=" + prefix, app)
        profile = plistlib.loads(run("security", "cms", "-D", "-i", contents / "embedded.provisionprofile"))
        require(Path(prefix + "0").read_bytes() in profile["DeveloperCertificates"],
                "App signing certificate is absent from the provisioning profile")
    print("Local app checks passed:", info["CFBundleShortVersionString"], info["CFBundleVersion"])


def check_pkg(pkg, team):
    """Verify installer trust, expected identity type and team before delivery."""
    output = run("pkgutil", "--check-signature", pkg).decode()
    require(any(("3rd Party Mac Developer Installer:" in line or "Mac Installer Distribution:" in line)
                and "(" + team + ")" in line for line in output.splitlines()),
            "Expected a Mac App Store installer certificate for the specified team")
    print(output)


def build(args):
    """Use a new staging directory for each build. Never modify the GitHub .app."""
    require(args.config.lower() == "release", "Use --config Release")
    require(args.version not in ("0.0", "0.0.0"), "Fetch a release tag or supply MAPPER_RELEASE_VERSION")
    require(args.notices and any(p.is_file() for p in Path(args.notices).rglob("*")),
            "Supply INDX_NOTICES_DIR with reviewed redistribution notices")
    require(not os.environ.get("DESTDIR"), "Unset DESTDIR for Store packaging")
    team = setting("APPLE_TEAM_ID")
    identity = setting("MAS_APP_IDENTITY")
    installer = setting("MAS_INSTALLER_IDENTITY")
    require(identity.startswith(("Apple Distribution:", "3rd Party Mac Developer Application:"))
            and identity.endswith("(" + team + ")"), "Expected a Mac App Store app signing identity")
    require(installer.startswith(("3rd Party Mac Developer Installer:", "Mac Installer Distribution:"))
            and installer.endswith("(" + team + ")"), "Expected a Mac App Store installer identity")
    profile = Path(setting("MAS_PROFILE")).expanduser().resolve(strict=True)
    entitlements = profile_info(profile, team)
    base = args.build_dir.resolve()
    out = base / "store"
    out.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=base) as tmp:
        stage = Path(tmp)
        run(args.cmake, "--install", base, "--config", args.config, "--prefix", stage)
        app = stage / (NAME + ".app")
        contents = app / "Contents"
        info_path = contents / "Info.plist"
        info = plistlib.loads(info_path.read_bytes())
        require(info["CFBundleIdentifier"] == BUNDLE and info["CFBundleShortVersionString"] == args.version,
                "Bundle metadata differs from the configured project")
        counter = Path.home() / "Library/Application Support" / BUNDLE / "StoreBuilds"
        number = reserve(counter, args.number)
        print("Reserved build", number, flush=True)
        info.update(CFBundleVersion=number, LSApplicationCategoryType="public.app-category.graphics-design",
                    NSHumanReadableCopyright="Copyright 2026 Salt City Software")
        info_path.write_bytes(plistlib.dumps(info))
        shutil.copyfile(profile, contents / "embedded.provisionprofile")
        permissions = stage / "Store.entitlements"
        permissions.write_bytes(plistlib.dumps(entitlements))
        # --deep is used only for verification. Never give the app sandbox
        # entitlements to a framework or a Qt plugin.
        command = ["codesign", "--force", "--sign", identity, "--timestamp=none"]
        for component in nested(contents):
            run(*command, component)
        run(*command, "--entitlements", permissions, app)
        check_app(app, team)
        stem = f"{NAME}-{args.version}-{number}"
        pkg = stage / (stem + ".pkg")
        run("productbuild", "--sign", installer, "--component", app, "/Applications", pkg)
        check_pkg(pkg, team)
        require(not (out / pkg.name).exists(), "Package already exists")
        pkg.rename(out / pkg.name)
        print("Verified installer:", out / pkg.name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="operation", required=True)
    create = commands.add_parser("build")
    create.add_argument("--build-dir", type=Path, required=True)
    for key in ("cmake", "config", "version", "number", "notices"):
        create.add_argument("--" + key, required=True)
    for action in ("verify", "validate", "upload"):
        commands.add_parser(action).add_argument("pkg", type=Path)
    args = parser.parse_args()
    require(sys.platform == "darwin", "Signing and validation require macOS with Xcode")
    if args.operation == "build":
        build(args)
        return
    check_pkg(args.pkg, setting("APPLE_TEAM_ID"))
    if args.operation == "verify":
        return
    auth = ["--apiKey", setting("ASC_KEY_ID"), "--apiIssuer", setting("ASC_ISSUER_ID")]
    # Validation is a separate, explicit network operation. Upload never
    # requests publication or changes the app's release policy.
    for action in (["validate", "upload"] if args.operation == "upload" else ["validate"]):
        subprocess.run(["xcrun", "altool", "--" + action + "-app", "-f", args.pkg,
                        "-t", "macos", *auth], check=True)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as exc:
        if getattr(exc, "stdout", None):
            print(exc.stdout.decode(errors="replace"), file=sys.stderr)
        sys.exit(str(exc))

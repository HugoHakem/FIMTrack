#!/usr/bin/env python3
"""Turn the FIMTrack of a pixi environment into an app that runs without pixi.

    pixi run bundle        ->  dist/FIMTrack-<version>-<os>-<arch>.{dmg,tar.gz,zip}

Copies the executable, the Qt plugins it needs and, recursively, every library they
load from the environment. Nothing is taken from outside the environment.
"""
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ENV = Path(os.environ["CONDA_PREFIX"]).resolve()
DIST = ROOT / "dist"
VERSION = re.search(r"project\(FIMTrack VERSION (\S+)", (ROOT / "src/CMakeLists.txt").read_text()).group(1)
QT_PLUGINS = ENV / ("Library/lib/qt6/plugins" if platform.system() == "Windows" else "lib/qt6/plugins")
OS = {"Darwin": "macos", "Linux": "linux", "Windows": "windows"}[platform.system()]
NAME = f"FIMTrack-{VERSION}-{OS}-{platform.machine().lower()}"
PLUGINS = {
    "macos": ["platforms/libqcocoa.dylib", "platforms/libqoffscreen.dylib", "styles/*", "printsupport/*"],
    "linux": ["platforms/libqxcb.so", "platforms/libqoffscreen.so", "xcbglintegrations/*", "printsupport/*"],
    "windows": ["platforms/qwindows.dll", "platforms/qoffscreen.dll", "styles/*", "printsupport/*"],
}[OS]
# Must come from the user's system: C library and graphics drivers
LINUX_SYSTEM = re.compile(r"^(ld-linux.*|lib(c|m|dl|rt|pthread|resolv|util|GL|GLX|EGL|OpenGL|GLdispatch|drm|gbm))\.so")


def run(*cmd):
    done = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"{' '.join(map(str, cmd))} failed:\n{done.stdout}{done.stderr}")
    return done.stdout


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(Path(src).resolve(), dst)  # resolve: copy the file, not the symlink
    dst.chmod(0o755)
    return dst


def copy_licenses(dst):
    dst.mkdir(parents=True, exist_ok=True)
    for f in [*ROOT.glob("LICENSE*.txt"), ROOT / "CREDITS.txt"]:
        shutil.copy(f, dst)


def copy_plugins(dst):
    files = [f for pattern in PLUGINS for f in QT_PLUGINS.glob(pattern) if f.is_file()]
    if not any("platforms" in str(f) for f in files):
        sys.exit(f"no Qt platform plugin found in {QT_PLUGINS}")
    return [(f, copy(f, dst / f.parent.name / f.name)) for f in files]


def collect(binaries, libdir, deps):
    """Copy all libraries reachable from `binaries` [(original, copy)] into libdir."""
    queue, seen, files = list(binaries), set(), {}
    while queue:
        original, _ = queue.pop()
        for name, path in deps(original):
            if name in seen:
                continue
            seen.add(name)
            real = Path(path).resolve()
            if real in files:  # second name of a library we already have
                (libdir / name).symlink_to(files[real].name)
            else:
                files[real] = copy(real, libdir / name)
                queue.append((path, files[real]))
    return seen, list(files.values())


def macos():
    app = DIST / "FIMTrack.app"
    contents = app / "Contents"
    exe = copy(ENV / "bin/FIMTrack", contents / "MacOS/FIMTrack")
    plugins = copy_plugins(contents / "PlugIns")
    (contents / "Resources").mkdir()
    shutil.copy(ROOT / "packaging/icon/fimtrack.icns", contents / "Resources/fimtrack.icns")
    (contents / "Resources/qt.conf").write_text("[Paths]\nPlugins = PlugIns\n")
    copy_licenses(contents / "Resources/licenses")

    def links(binary):
        return [line.split(" (")[0].strip() for line in run("otool", "-L", binary).splitlines()[1:]]

    def deps(binary):
        for link in links(binary):
            if link.startswith(("/usr/lib/", "/System/")):
                continue
            name = Path(link).name
            found = [p for p in (Path(binary).resolve().parent / name, ENV / "lib" / name) if p.exists()]
            if not found:
                sys.exit(f"{binary} needs {link}, which is not in the environment")
            if found[0].resolve() != Path(binary).resolve():
                yield name, found[0]

    names, libs = collect([(ENV / "bin/FIMTrack", exe)] + plugins, contents / "Frameworks", deps)
    # the app runs on the oldest macOS that all its libraries support
    minos = [re.search(r"(?:minos|LC_VERSION_MIN_MACOSX\n.*\n\s+version) (\d+\.\d+)", run("otool", "-l", f)) for f in [exe, *libs]]
    minos = max((m[1] for m in minos if m), key=lambda v: [int(x) for x in v.split(".")])
    plist = (ROOT / "packaging/macos/Info.plist.in").read_text()
    (contents / "Info.plist").write_text(plist.replace("@VERSION@", VERSION).replace("@MINOS@", minos))

    # the executable comes last: it can only be signed once everything it uses is
    for f in [*libs, *(p for _, p in plugins), exe]:
        args = []
        for link in links(f):
            if Path(link).name in names:
                args += ["-change", link, f"@executable_path/../Frameworks/{Path(link).name}"]
        for rpath in set(re.findall(r"cmd LC_RPATH\n.*\n\s+path (.+?) \(offset", run("otool", "-l", f))):
            args += ["-delete_rpath", rpath]
        if f.suffix == ".dylib":
            args += ["-id", f"@executable_path/../Frameworks/{f.name}"]
        if args:
            run("install_name_tool", *args, f)
        run("codesign", "--force", "--sign", "-", f)  # ad-hoc: required to run on Apple silicon
    run("codesign", "--force", "--sign", "-", app)
    run("codesign", "--verify", "--deep", "--strict", app)

    staging = DIST / "dmg"
    staging.mkdir()
    run("ditto", app, staging / "FIMTrack.app")
    (staging / "Applications").symlink_to("/Applications")
    run("hdiutil", "create", "-volname", "FIMTrack", "-srcfolder", staging, "-ov", "-format", "UDZO", DIST / f"{NAME}.dmg")
    shutil.rmtree(staging)
    return DIST / f"{NAME}.dmg"


def linux():
    folder = DIST / NAME
    exe = copy(ENV / "bin/FIMTrack", folder / "bin/FIMTrack")
    plugins = copy_plugins(folder / "plugins")
    (folder / "bin/qt.conf").write_text("[Paths]\nPrefix = ..\nPlugins = plugins\n")

    def deps(binary):
        # not ldd: it reports only one of several names for the same file (BLAS/LAPACK)
        for name in run("patchelf", "--print-needed", binary).split():
            if LINUX_SYSTEM.match(name):
                continue
            found = ENV / "lib" / name
            if not found.exists():  # some are in a folder of their own, e.g. lib/pulseaudio
                found = next((ENV / "lib").glob(f"*/{name}"), None)
            if not found:
                sys.exit(f"{binary} needs {name}, which is not in the environment")
            yield name, found

    names, libs = collect([(ENV / "bin/FIMTrack", exe)] + plugins, folder / "lib", deps)
    for f in [exe, *(p for _, p in plugins), *libs]:
        up = os.path.relpath(folder / "lib", f.parent)
        run("patchelf", "--set-rpath", "$ORIGIN" if up == "." else f"$ORIGIN/{up}", f)
    shutil.copy(ROOT / "src/GUI/fimtrack.png", folder / "fimtrack.png")
    copy_licenses(folder / "licenses")
    launcher = folder / "FIMTrack"
    launcher.write_text((ROOT / "packaging/linux/FIMTrack.sh").read_text())
    launcher.chmod(0o755)
    out = DIST / f"{NAME}.tar.gz"
    with tarfile.open(out, "w:gz") as tar:
        tar.add(folder, NAME)
    return out


def windows():
    import pefile

    folder = DIST / NAME
    lib = ENV / "Library"
    search = {p.name.lower(): p for d in (lib / "lib", ENV, lib / "bin") if d.exists() for p in d.glob("*.dll")}
    exe = copy(lib / "bin/FIMTrack.exe", folder / "FIMTrack.exe")
    plugins = copy_plugins(folder / "plugins")
    (folder / "qt.conf").write_text("[Paths]\nPlugins = plugins\n")

    def deps(binary):
        pe = pefile.PE(str(binary), fast_load=True)
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY[f"IMAGE_DIRECTORY_ENTRY_{d}"] for d in ("IMPORT", "DELAY_IMPORT")])
        for entry in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []) + getattr(pe, "DIRECTORY_ENTRY_DELAY_IMPORT", []):
            name = entry.dll.decode()
            if name.lower() in search:  # everything else ships with Windows
                yield name.lower(), search[name.lower()]

    copy_licenses(folder / "licenses")
    collect([(lib / "bin/FIMTrack.exe", exe)] + plugins, folder, deps)
    return Path(shutil.make_archive(str(DIST / NAME), "zip", DIST, NAME))


if __name__ == "__main__":
    shutil.rmtree(DIST, ignore_errors=True)
    DIST.mkdir()
    out = {"macos": macos, "linux": linux, "windows": windows}[OS]()
    print(f"{out} ({out.stat().st_size / 1e6:.0f} MB)")

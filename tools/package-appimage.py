#!/usr/bin/env python3
"""Assemble a type 2 AppImage without executing target code."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
# Keep glibc and the graphics driver stack matched to the user's system.
SYSTEM = re.compile(
    r"(?:ld-linux-.*|lib(?:c|dl|m|pthread|resolv|rt|util|anl|mvec|"
    r"GL|GLX|GLdispatch|OpenGL|EGL|GLESv[12]|drm|gbm)\.so\..*)"
)


def dependencies(path, machine):
    with path.open("rb") as stream:
        header = stream.read(20)
    if header[:6] != b"\x7fELF\x02\x01" or int.from_bytes(header[18:20], "little") != machine:
        raise SystemExit(f"Wrong ELF architecture: {path}")
    dynamic = subprocess.check_output(["readelf", "-dW", path], text=True)
    # Debian packages can hard-code helper directories (libproxy, PulseAudio).
    # A DT_RUNPATH on the importer suppresses the executable's inherited RPATH.
    if "(RUNPATH)" in dynamic or ("(RPATH)" in dynamic and path.name != "MMArchiveX"):
        subprocess.run(["patchelf", "--remove-rpath", path], check=True)
    return re.findall(r"\(NEEDED\).*?\[([^]/]+)\]", dynamic)


def bundle(app, stage, arch, sysroot, qt):
    triple = f"{arch}-linux-gnu"
    machine = {"x86_64": 62, "aarch64": 183}[arch]
    multiarch = sysroot / "usr/lib" / triple
    search = [qt / "lib" / triple, qt / "lib", multiarch, multiarch / "pulseaudio", multiarch / "libproxy",
              sysroot / "usr/lib", sysroot / "lib" / triple, sysroot / "lib"]
    plugin_dirs = [qt / "plugins", qt / "lib/qt6/plugins", qt / "lib" / triple / "qt6/plugins"]
    plugins = next((p for p in plugin_dirs if (p / "platforms/libqxcb.so").exists()), None)
    if not plugins:
        raise SystemExit(f"No Qt XCB plugin in {qt}. Install qt6-qpa-plugins.")
    usr = app / "usr"
    lib = usr / "lib"
    lib.mkdir(parents=True)
    (usr / "bin").mkdir()
    executable = usr / "bin/MMArchiveX"
    shutil.copy2(stage / "bin/MMArchiveX", executable)
    shutil.copy2(stage / "bin/mmarch", usr / "bin/mmarch")
    shutil.copytree(stage / "share", usr / "share")
    shutil.copy2(ROOT / "resources/mmarchivex.desktop", app)
    shutil.copy2(ROOT / "resources/mmarchivex.svg", app)
    (app / ".DirIcon").symlink_to("mmarchivex.svg")
    (app / "AppRun").symlink_to("usr/bin/MMArchiveX")
    (usr / "bin/qt.conf").write_text("[Paths]\nPrefix=..\nPlugins=plugins\n")
    # Inherited by transitive imports without altering the environment of external tools.
    subprocess.run(["patchelf", "--force-rpath", "--set-rpath", "$ORIGIN/../lib", executable], check=True)

    sources = set()
    queue = [executable, usr / "bin/mmarch"]
    for pattern in (
        "platforms/libqxcb.so", "platforms/libqwayland*.so", "platforms/libqoffscreen.so",
        "xcbglintegrations/*.so", "wayland-decoration-client/*.so",
        "wayland-shell-integration/*.so", "wayland-graphics-integration-client/*.so",
        "multimedia/libffmpegmediaplugin.so", "imageformats/libq*.so",
        "iconengines/libqsvgicon.so", "networkinformation/*.so", "tls/*.so",
        "platforminputcontexts/libcompose*.so", "platforminputcontexts/libibus*.so",
    ):
        for src in sorted(plugins.glob(pattern)):
            dest = usr / "plugins" / src.relative_to(plugins)
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(src, dest)
            sources.add(src)
            queue.append(dest)
    for required in ("platforms/libqwayland-generic.so", "imageformats/libqsvg.so",
                     "multimedia/libffmpegmediaplugin.so"):
        if not (usr / "plugins" / required).is_file():
            raise SystemExit(f"Missing {required} in {plugins}. Install qt6-wayland, qt6-svg-plugins and qt6-multimedia-dev.")

    # Read DT_NEEDED from the app, plugins and every newly discovered library.
    while queue:
        path = queue.pop()
        for name in dependencies(path, machine):
            if SYSTEM.fullmatch(name) or (lib / name).exists():
                continue
            src = next((p / name for p in search if (p / name).is_file()), None)
            if not src or (not src.resolve().is_relative_to(sysroot) and not src.resolve().is_relative_to(qt)):
                raise SystemExit(f"Missing target library {name} needed by {path.name}")
            shutil.copy2(src, lib / name)
            sources.add(src)
            queue.append(lib / name)
    licenses = usr / "share/licenses"
    licenses.mkdir(exist_ok=True)
    for name in ("LICENSE", "THIRD_PARTY_NOTICES.md"):
        shutil.copy2(ROOT / name, licenses)
    docs = sysroot / "usr/share/doc"
    if sysroot == Path("/") and shutil.which("dpkg-query"):
        owners = subprocess.check_output(["dpkg-query", "-S", f"{multiarch}/*.so*"], text=True)
        packages = {row.split(":")[0] for row in owners.splitlines()
                    if Path(row.partition(": ")[2]) in sources}
    elif sysroot.is_relative_to(ROOT / "build-sysroots"):
        # Extracted Debian packages have no dpkg database. Include all SDK notices.
        packages = {p.name for p in docs.iterdir()}
    else:
        packages = set()
        print("Custom sysroot: supply third-party license notices before publishing.", file=sys.stderr)
    for package in sorted(packages):
        notice = docs / package / "copyright"
        if notice.is_file() and notice.resolve().is_relative_to(sysroot):
            shutil.copy2(notice, licenses / (package + ".copyright"))
    # Debian's copyright files refer to these shared license texts.
    common = Path("/usr/share/common-licenses")
    if common.is_dir():
        shutil.copytree(common, licenses / "common-licenses")
    print(f"Bundled {len(list(lib.iterdir()))} libraries for {arch}", flush=True)


def main():
    variant, arch, target, prefix = sys.argv[1:]
    sysroot = Path(target or "/").resolve()
    qt = Path(prefix).resolve() if prefix else sysroot / "usr"
    os.environ["LC_ALL"] = "C"
    for tool in ("patchelf", "readelf"):
        if not shutil.which(tool):
            raise SystemExit(f"AppImage packaging requires {tool}. See README.md.")
    runtime = subprocess.check_output([ROOT / "tools/appimage-runtime.sh", arch], text=True).strip()
    squash = shutil.which("mksquashfs") or ROOT / "build-appimage/squashfs/usr/bin/mksquashfs"
    output = DIST / f"MMArchiveX-{arch}.AppImage"
    with tempfile.TemporaryDirectory(dir=DIST, prefix=".appimage-") as tmp:
        app = Path(tmp) / "AppDir"
        bundle(app, DIST / variant, arch, sysroot, qt)
        fs = Path(tmp) / "root.squashfs"
        subprocess.run([squash, app, fs, "-noappend", "-all-root", "-no-xattrs", "-no-progress",
                        "-quiet", "-processors", os.getenv("CMAKE_BUILD_PARALLEL_LEVEL", "2"),
                        "-comp", "zstd", "-Xcompression-level", "10"], check=True)
        image = Path(tmp) / output.name
        with image.open("wb") as stream:
            for part in (Path(runtime), fs):
                with part.open("rb") as src:
                    shutil.copyfileobj(src, stream)
        image.chmod(0o755)
        image.replace(output)
    print(f"AppImage: {output}")


if __name__ == "__main__":
    main()

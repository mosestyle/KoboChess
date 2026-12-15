"""Verify the ARM stage against the selected firmware before publishing a local test ZIP."""
import hashlib
import shlex
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

from elftools.elf.elffile import ELFFile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/arm"
TC = "arm-kobo-linux-gnueabihf"
TOOLS = BUILD / "x-tools" / TC
SYS = TOOLS / TC / "sysroot/lib"
NAME = "KoboChess-v0.3.6-KoboClaraBW.zip"
FIRMWARE = {"libc.so.6", "libm.so.6", "libdl.so.2", "libpthread.so.0",
            "librt.so.1", "ld-linux-armhf.so.3", "libresolv.so.2"}


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


def run(*args, **kwargs):
    return subprocess.run(args, check=True, **kwargs)


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def copy(source, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, dest, follow_symlinks=True)
    dest.chmod(0o644)


def inspect(path):
    with path.open("rb") as f:
        elf = ELFFile(f)
        check(elf.elfclass == 32 and elf.little_endian and elf["e_machine"] == "EM_ARM"
              and elf["e_flags"] & 0x400, f"Not hard-float ARM32: {path}")
        for segment in elf.iter_segments():
            if segment["p_type"] == "PT_INTERP":
                check(segment.get_interp_name() == "/lib/ld-linux-armhf.so.3", path)
        dynamic = elf.get_section_by_name(".dynamic")
        needed = {t.needed for t in dynamic.iter_tags("DT_NEEDED")}
        for kind in ("DT_RPATH", "DT_RUNPATH"):
            for entry in dynamic.iter_tags(kind):
                value = getattr(entry, kind[3:].lower())
                allowed = {"$ORIGIN", "$ORIGIN/../../lib", "/mnt/onboard/.adds/kobochess/qt/lib"}
                check(set(value.split(":")) <= allowed, f"Bad loader path {value} in {path}")
        definitions = elf.get_section_by_name(".gnu.version_d")
        requires = elf.get_section_by_name(".gnu.version_r")
        provided = {next(aux).name for _, aux in definitions.iter_versions()} if definitions else set()
        versions = {v.name: {a.name for a in aux} for v, aux in requires.iter_versions()} if requires else {}
        return needed, provided, versions


def verify_elf(binaries, library, emulator):
    for lib in FIRMWARE:
        copy(BUILD / "sys/lib" / lib, emulator / "lib" / lib)
    all_files = {p.name: p for p in (emulator/"lib").iterdir()}
    all_files.update({p.name: p for p in binaries})
    info = {name: inspect(path) for name, path in all_files.items()}
    for name, (needed, _, versions) in info.items():
        check(not needed.difference(info), f"{name}: missing {needed.difference(info)}")
        for provider, required in versions.items():
            missing = required - info[provider][1]
            check(not missing, f"{name}: {provider} lacks {missing}")
        if name not in FIRMWARE:
            path = all_files[name]
            run("file", path)
            attrs = subprocess.check_output([TC+"-readelf", "-A", path], text=True)
            check("Tag_CPU_arch: v7\n" in attrs and "Tag_ABI_VFP_args: VFP registers" in attrs,
                  f"ARM attributes: {path}\n{attrs}")
            print(name, "needs", sorted(needed), "symbol versions", sorted(set().union(*versions.values())))
    check(not any((library / name).exists() for name in FIRMWARE), "Firmware in package")


def smoke(base, emulator, work):
    # Only offscreen is allowed here. The Kobo plugin is loaded but never opens the panel.
    offscreen = work / "test-plugins/platforms/libqoffscreen.so"
    copy(BUILD / "qt/plugins/platforms/libqoffscreen.so", offscreen)
    # Keep the older guest glibc from reading the build host's locale archive.
    qemu = ["qemu-arm", "-cpu", "cortex-a7", "-L", str(emulator), "-E", "LC_ALL=C", "-E", "LANG=C",
            "-E", "LD_BIND_NOW=1", "-E", f"LD_LIBRARY_PATH={base}/qt/lib",
            "-E", f"QT_PLUGIN_PATH={offscreen.parents[1]}", "-E", "QT_QPA_PLATFORM=offscreen",
            "-E", f"QT_QPA_FONTDIR={base}/qt/lib/fonts"]
    run(*qemu, BUILD / "core-arm", timeout=120)
    run(*qemu, base / "display-dump", "--self-test", cwd=work, timeout=15)
    check((work / "diagnostic-frame.ppm").read_bytes() ==
          b"P6\n2 1\n255\n\xff\0\0\0\xff\0", "ARM framebuffer pixel conversion")
    run(*qemu, base / "kobochess", "--smoke-test", "--check-qpa", "--capture", cwd=BUILD, timeout=90)
    run(*qemu, BUILD / "replay/touch-replay", "--smoke-test", timeout=90)
    sf = subprocess.check_output([*qemu, base / "stockfish", "go depth 2"], timeout=45, text=True)
    check("Stockfish 11" in sf and "bestmove " in sf, sf)
    # User-mode QEMU doesn't generally register a binfmt handler for execve in the guest.
    # The test-only wrapper starts a second emulator for exactly the staged Stockfish.
    wrapper = work / "run-sf"
    wrapper.write_text("#!/bin/sh\nexec " + shlex.join([*qemu, str(base/"stockfish")]) + "\n")
    wrapper.chmod(0o755)
    run(*qemu, "-E", f"KOBOCHESS_ENGINE={wrapper}", base/"kobochess",
        "--smoke-test", "--uci-test", "--expect-stockfish", timeout=60)


def notices(stage):
    licenses = stage / "licenses"
    copy(ROOT / "LICENSE", licenses / "KoboChess-GPL3.txt")
    for source, name in [
        ("stockfish/Copying.txt", "Stockfish-GPL3.txt"), ("stockfish/AUTHORS", "Stockfish-AUTHORS.txt"),
        ("qpa/LICENSE", "Kobo-QPA-GPL3.txt"), ("qpa/FBInk/LICENSE", "FBInk-GPL3.txt"),
        ("qpa/FBInk/i2c-tools/COPYING.LGPL", "libi2c-LGPL.txt"),
        ("qtbase/LICENSE.LGPLv3", "Qt-LGPL3.txt"), ("qtbase/LICENSE.GPL3", "Qt-GPL3.txt"),
        (TOOLS/"share/licenses/gcc/COPYING.RUNTIME", "GCC-runtime-exception.txt"),
        ("/usr/share/doc/fonts-dejavu-core/copyright", "DejaVu.txt")]:
        copy(BUILD / source, licenses / name)
    for p in (BUILD / "qtbase/src/3rdparty").rglob("*"):
        if p.is_file() and (p.name.lower().startswith(("license", "copying", "copyright", "qt_attribution"))
                            or p.name.lower() in ("ftl.txt", "notice", "notice.txt", "authors")):
            copy(p, licenses / p.relative_to(BUILD))
    (licenses / "NOTICE.txt").write_text(
        "KoboChess 0.3.6 experimental local build. See README.md before redistribution.\n"
        "Stockfish 11 (authors listed separately), GPLv3+, standalone UCI process.\n"
        "Rain92 Kobo QPA and NiLuJe FBInk, GPLv3. libi2c under LGPL.\n"
        "QtBase 5.15.19 KDE, dynamically linked, LGPLv3. Third-party notices and sources included.\n"
        "GCC 14.4 runtime libraries, GPLv3 with GCC Runtime Library Exception 3.1.\n"
        "DejaVu Sans and DejaVu Sans Bold, see DejaVu.txt. No warranty.\n"
        "Original sources, modifications and build instructions in sources.tar.gz.\n"
        "Qt libraries may be replaced. Reverse engineering for debugging such changes is permitted.\n")


def sources(stage, work):
    # Archive only tracked third-party files, excluding generated objects and firmware.
    tree = work / "source"
    tree.mkdir()
    repos = ["qtbase", "stockfish", "qpa", "qpa/FBInk", "qpa/FBInk/i2c-tools"]
    for repo in repos:
        dest = tree / repo
        dest.mkdir(parents=True, exist_ok=True)
        archive = work / "repo.tar"
        run("git", "-C", BUILD/repo, "archive", "-o", archive, "HEAD")
        run("tar", "-xf", archive, "-C", dest)
    copy(BUILD/"setup/qt5/patches/qt5.15.patch", tree/"setup/qt5/patches/qt5.15.patch")
    for name in ("src", "tests", "scripts", "install/.adds/kobochess/launch.sh", "install/.adds/nm/kobochess",
                 ".github/workflows", "README.md", "STARTPROMPT.md",
                 "CMakeLists.txt", "KoboChess.pro", "LICENSE", ".gitattributes", ".gitignore"):
        p = ROOT / name
        for entry in (p.rglob("*") if p.is_dir() else [p]):
            if entry.is_file() and "__pycache__" not in entry.parts and entry.name not in ("game.json", "launch.log"):
                copy(entry, tree / "KoboChess" / entry.relative_to(ROOT))
    run("tar", "--sort=name", "--mtime=@0", "--owner=0", "--group=0",
        "-czf", stage/"sources.tar.gz", "-C", tree, ".")
    run("gzip", "-t", stage/"sources.tar.gz")


def verify_fat(stage):
    # Unprivileged test on a throwaway filesystem image. Never open a device.
    image = stage.parent / "test.fat"
    with image.open("xb") as f:
        f.truncate(128 * 1024 * 1024)
    run("mformat", "-i", image, "-F", "::")
    run("mmd", "-i", image, "::/.adds", "::/.adds/kobochess", "::/.adds/nm")
    for keep in ("kobochess/game.json", "nm/config"):
        run("mcopy", "-i", image, "-", "::/.adds/" + keep, input=b"preserve")
    run("mcopy", "-i", image, "-s", "-o", stage/".adds/kobochess", "::/.adds/")
    run("mcopy", "-i", image, stage/".adds/nm/kobochess", "::/.adds/nm/")
    target = stage.parent / "roundtrip"
    target.mkdir()
    run("mcopy", "-i", image, "-s", "::/.adds", target)
    for p in (stage/".adds").rglob("*"):
        if p.is_file():
            check(digest(p) == digest(target / p.relative_to(stage)), p)
    for keep in ("kobochess/game.json", "nm/config"):
        check((target / ".adds" / keep).read_bytes() == b"preserve", keep)
    print("PASS FAT32 round trip, existing save and menu configuration preserved")


def pack(stage):
    dist = ROOT / "build/dist"
    dist.mkdir(exist_ok=True)
    output = dist / NAME
    pending = stage.parent / NAME
    files = sorted(p for p in stage.rglob("*") if p.is_file())
    manifest = {}
    with zipfile.ZipFile(pending, "w", zipfile.ZIP_DEFLATED) as z:
        for p in files:
            name = p.relative_to(stage).as_posix()
            check(not p.is_symlink() and p.stat().st_size and p.name != "game.json", name)
            check(name.lower() not in manifest and all(':' not in part and not part.endswith(('.', ' '))
                  for part in p.relative_to(stage).parts), name)
            check(not name.startswith(".adds/nm/") or name == ".adds/nm/kobochess", name)
            manifest[name.lower()] = digest(p)
            entry = zipfile.ZipInfo(name)
            entry.external_attr = 0o100644 << 16
            z.writestr(entry, p.read_bytes(), compress_type=zipfile.ZIP_STORED if name.endswith(".gz")
                       else zipfile.ZIP_DEFLATED)
        z.writestr("SHA256SUMS", "".join(f"{digest(p)}  {p.relative_to(stage).as_posix()}\n" for p in files))
    with zipfile.ZipFile(pending) as z:
        check(z.testzip() is None, "CRC")
        for name in z.namelist():
            if name != "SHA256SUMS":
                check(hashlib.sha256(z.read(name)).hexdigest() == manifest[name.lower()], name)
    pending.replace(output)
    checksum = f"{digest(output)}  {NAME}\n"
    (dist / (NAME+".sha256")).write_text(checksum)
    copy(stage / ".adds/kobochess/display-dump", dist / "display-dump")
    print(checksum)


def main():
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp:
        work = Path(tmp)
        stage = work/"stage"
        base = stage/".adds/kobochess"
        library = base/"qt/lib"
        binaries = []
        for source, dest in [("app/kobochess", "kobochess"), ("guard", "guard"), ("display-dump", "display-dump"), ("sf-arm", "stockfish"),
                             ("plugin/libkobo.so", "qt/plugins/platforms/libkobo.so")]:
            copy(BUILD/source, base/dest)
            binaries.append(base/dest)
        for lib in ("libQt5Widgets.so.5", "libQt5Gui.so.5", "libQt5Core.so.5",
                    "libstdc++.so.6", "libgcc_s.so.1"):
            copy((SYS if not lib.startswith("libQt") else BUILD/"qt/lib") / lib, library/lib)
            binaries.append(library/lib)
        for p in binaries:
            p.chmod(0o755)
            run(TC+"-strip", "--strip-unneeded", p)
        for name in ("DejaVuSans.ttf", "DejaVuSans-Bold.ttf"):
            copy(Path("/usr/share/fonts/truetype/dejavu")/name, library/"fonts"/name)
        for name in (".adds/kobochess/launch.sh", ".adds/nm/kobochess"):
            copy(ROOT/"install"/name, stage/name)
            check(b"\r" not in (stage/name).read_bytes(), "CRLF in launcher/menu")
        (base/"qt.conf").write_text("[Paths]\nPrefix=qt\nPlugins=plugins\nLibraries=lib\n")
        copy(ROOT/"README.md", stage/"README.md")
        copy(ROOT/"LICENSE", stage/"LICENSE")
        verify_elf(binaries, library, work/"emulator")
        smoke(base, work/"emulator", work)
        verify_fat(stage)
        notices(stage)
        sources(stage, work)
        pack(stage)
        # Export the exact verified package binaries for small device updates.
        runtime = ROOT / "build/dist/verified-runtime"
        for name in ("kobochess", "guard", "qt/plugins/platforms/libkobo.so"):
            copy(base/name, runtime/name)
        (runtime/"SHA256SUMS").write_text("".join(
            digest(runtime/name) + "  " + name + "\n"
            for name in ("kobochess", "guard", "qt/plugins/platforms/libkobo.so")))


if __name__ == "__main__":
    main()

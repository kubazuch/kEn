#!/usr/bin/env python3
"""Builds the apps that use kEn against this working copy, to find breaking changes before a release.

    python scripts/build_consumers.py                      # every app found next to kEn
    python scripts/build_consumers.py myapp --test         # one app, and run its tests

An app is a repository next to the kEn directory (see --apps-dir) with kEn as its submodule "kEn" and a CMake preset
of the requested name. Its files are copied to build/consumers/<app>, with
this kEn in place of the submodule, and built there: neither the app's directory nor its submodule is touched.
Uncommitted changes of both are included. Later runs copy and build only what changed.
"""

import argparse
import concurrent.futures
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys

KEN = pathlib.Path(__file__).resolve().parent.parent
STAGE = KEN / "build" / "consumers"
KEEP = {"build"}  # top-level directories of a staged app that are not copies


def find_apps(args):
    """Names of the repositories in the apps directory that have a submodule at kEn/ and the requested preset."""
    apps = []
    for modules in sorted(args.apps_dir.glob("*/.gitmodules")):
        presets = modules.parent / "CMakePresets.json"
        has_ken = re.search(r"^\s*path\s*=\s*kEn\s*$", modules.read_text(encoding="utf-8"), re.MULTILINE)
        if has_ken and presets.is_file() and f'"{args.preset}"' in presets.read_text(encoding="utf-8"):
            apps.append(modules.parent.name)
    return apps


def repo_files(repo):
    """Tracked and new files of a repository, without ignored ones, deleted ones and submodules."""
    output = subprocess.run(
        ["git", "-C", str(repo), "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        check=True, stdout=subprocess.PIPE).stdout.decode("utf-8")
    return sorted({name for name in output.split("\0") if name and (repo / name).is_file()})


def sync(files, target):
    """Makes target hold exactly files ({relative path: source}), leaving unchanged files alone.

    A copy gets the current time, not that of its source: a source edited while the previous build was running is older
    than the objects of that build, which would then not be rebuilt.
    """
    for name, source in files.items():
        copy = target / name
        info = source.stat()
        if copy.is_file():
            old = copy.stat()
            if old.st_size == info.st_size and old.st_mtime_ns > info.st_mtime_ns:
                continue
        copy.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy(source, copy)

    for root, dirs, names in os.walk(target):
        relative = pathlib.Path(root).relative_to(target)
        if relative == pathlib.Path("."):
            dirs[:] = [name for name in dirs if name not in KEEP]
        for name in names:
            if (relative / name).as_posix() not in files:
                (pathlib.Path(root) / name).unlink()


def run(app, step, command, mode="a"):
    """Runs one step in the staged app, logging to <app>.log. Returns an error message or None."""
    log_path = STAGE / f"{app}.log"
    with open(log_path, mode, encoding="utf-8") as log:
        log.write(f"$ {' '.join(command)}\n")
        log.flush()
        result = subprocess.run(command, cwd=STAGE / app, stdout=log, stderr=subprocess.STDOUT)
    return None if result.returncode == 0 else f"{step} failed, see {log_path}"


def configure(app, args):
    source = args.apps_dir / app
    if not (source / "CMakeLists.txt").is_file():
        return f"not found in {args.apps_dir}"

    files = {name: source / name for name in repo_files(source)}
    files.update({f"kEn/{name}": KEN / name for name in repo_files(KEN)})
    (STAGE / app).mkdir(parents=True, exist_ok=True)
    sync(files, STAGE / app)
    return run(app, "configure", [
        "cmake", f"--preset={args.preset}", "-DGENERATE_CLANGD_FILE=OFF",
        f"-DKEN_DEPS_SOURCE_DIR={(KEN / 'build' / '_deps').as_posix()}"], mode="w")


def build(app, args):
    error = run(app, "build", ["cmake", "--build", f"--preset={args.preset}"])
    if error is None and args.test:
        error = run(app, "test", ["ctest", "--test-dir", f"build/{args.preset}", "--output-on-failure",
                                        "-j", str(os.cpu_count() or 1)])
    return error


def main():
    default_preset = "windows-clang-debug" if platform.system() == "Windows" else "linux-clang-debug"
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("apps", nargs="*", metavar="app", help="apps to build (default: all that are found)")
    parser.add_argument("--apps-dir", type=pathlib.Path, default=KEN.parent, help="directory that holds the apps")
    parser.add_argument("--preset", default=default_preset, help="CMake preset (default: %(default)s)")
    parser.add_argument("--test", action="store_true", help="run the apps' tests as well")
    args = parser.parse_args()

    apps = list(dict.fromkeys(args.apps or find_apps(args)))
    if not apps:
        parser.error(f"no apps found in {args.apps_dir}")
    failed = False
    # Configuring is mostly serial, so it runs for all apps at once; a build uses every core, so one app at a time
    with concurrent.futures.ThreadPoolExecutor(len(apps)) as pool:
        errors = pool.map(lambda app: configure(app, args), apps)
        for app, error in zip(apps, errors):
            error = error or build(app, args)
            failed |= error is not None
            print(f"{app}: {error or 'ok'}", flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

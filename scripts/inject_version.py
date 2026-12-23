"""
ESP32 App Foundation (c) 2026 CB Labs

PlatformIO pre-build script: scripts/inject_version.py
Description: Single source of truth for build version and board-count flags.

    Golden source: git tags on HEAD — all tags pointing at HEAD are read,
                   each is parsed via scripts/semver_tags.py, and the highest
                   version is selected. This is robust against multiple tags
                   sharing the same commit (e.g. v0.0.4 + v0.0.5 both on HEAD).
    Fallback:      0.0.1 (channel=3/stable, pre_num=0) for untagged builds.

    Injects the following build flags:
        -DVERSION_MAJOR=N
        -DVERSION_MINOR=N
        -DVERSION_PATCH=N
        -DVERSION_CHANNEL=N   (0=dev, 1=beta, 2=rc, 3=stable)
        -DVERSION_PRE_NUM=N
        -DBUILD_VERSION="N.N.N[-channel.pre]"
        -DMAX_OTA_BOARDS=N    (count of hardware envs in platformio.ini default_envs)

    No version or board-count flags should appear in platformio.ini —
    this script is the sole owner.
"""

try:
    Import("env")
except Exception:
    env = None

import configparser
import os
import subprocess
import sys


def _resolve_scripts_dir(scons_env=None):
    """Resolve the directory containing inject_version.py and semver_tags.py."""
    if scons_env is not None:
        try:
            scripts = scons_env.GetProjectOption("extra_scripts")
            if isinstance(scripts, str):
                scripts = [scripts]
            own = next((s for s in scripts if "inject_version" in s), None)
            if own:
                own_path = own.split(":", 1)[-1].strip()
                if not os.path.isabs(own_path):
                    project_dir = scons_env.subst("$PROJECT_DIR") or os.getcwd()
                    own_path = os.path.join(project_dir, own_path)
                return os.path.dirname(os.path.normpath(os.path.abspath(own_path)))
        except Exception:
            pass
    return os.path.dirname(os.path.abspath(__file__))


_SCRIPTS_DIR = _resolve_scripts_dir(env)
if _SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, _SCRIPTS_DIR)

import semver_tags  # noqa: E402


def _count_ota_boards(project_dir=None):
    """Return the number of hardware build environments from platformio.ini.

    Reads [platformio] default_envs, which is the canonical single declaration
    of which boards are built and released. This count drives MAX_OTA_BOARDS
    (and therefore MAX_RELEASE_ASSETS in GithubClient.hpp) so that adding a
    board to platformio.ini is the only change required.

    Returns a safe fallback of 8 if the file cannot be read.
    """
    cfg = configparser.ConfigParser()
    try:
        ini_path = os.path.join(project_dir or os.getcwd(), "platformio.ini")
        cfg.read(ini_path)
        raw = cfg.get("platformio", "default_envs", fallback="")
        boards = [e.strip() for e in raw.replace("\n", ",").split(",") if e.strip()]
        count = len(boards)
        if count == 0:
            print("[inject_version] WARNING: default_envs is empty — "
                  "defaulting MAX_OTA_BOARDS=8")
            return 8
        print(f"[inject_version] Board count from default_envs: {count} "
              f"({', '.join(boards)})")
        return count
    except Exception as exc:
        print(f"[inject_version] WARNING: could not read platformio.ini "
              f"({exc}) — defaulting MAX_OTA_BOARDS=8")
        return 8


def _parse_tag(tag):
    """Parse a tag string using semver_tags into (sort_key, components_dict).

    Returns None for non-SemVer tags. Raises ValueError if a matching SemVer
    tag overflows component bounds.
    """
    ver = semver_tags.parse_tag(tag)
    if ver is None:
        return None
    chan_str = None if ver.channel == "stable" else ver.channel
    return ver.key, {
        "major": ver.major,
        "minor": ver.minor,
        "patch": ver.patch,
        "channel": ver.channel_rank,
        "channel_str": chan_str,
        "pre_num": ver.pre,
    }


def _fail_build(message):
    """Fail the build loudly under SCons or raise ValueError when run directly."""
    print(f"[inject_version] ERROR: {message}", file=sys.stderr)
    if env is not None and hasattr(env, "Exit"):
        env.Exit(1)
    raise ValueError(message)


def _get_tags_on_head():
    """Return a list of tag names for the current HEAD, or [] when none exist.

    Two-strategy lookup — both are attempted before giving up:

    Strategy 1 — exact match (release builds):
        ``git tag --points-at HEAD`` returns every tag whose object is exactly
        the current HEAD commit.

    Strategy 2 — ancestor search (development / PA-commit builds):
        ``git describe --tags --abbrev=0 --match 'v*'`` walks the commit graph
        backwards to find the nearest reachable tag.

    Returns [] only when the repository has no tags at all in its history.
    """
    try:
        # --- Strategy 1: exact tag on HEAD (fastest, most precise) ---
        result = subprocess.run(
            ["git", "tag", "--points-at", "HEAD"],
            capture_output=True,
            text=True,
            timeout=5,
        )
        if result.returncode == 0:
            tags = [t.strip() for t in result.stdout.splitlines() if t.strip()]
            if tags:
                return tags

        # --- Strategy 2: nearest ancestor tag via git describe ---
        result = subprocess.run(
            ["git", "describe", "--tags", "--abbrev=0", "--match", "v*"],
            capture_output=True,
            text=True,
            timeout=5,
        )
        if result.returncode == 0:
            tag = result.stdout.strip()
            if tag:
                print(
                    f"[inject_version] WARNING: HEAD has no exact tag — "
                    f"using nearest ancestor: '{tag}'. "
                    f"Run 'git tag {tag} -f && git push origin --force {tag}' "
                    f"to retag HEAD before the next release."
                )
                return [tag]

    except (subprocess.TimeoutExpired, FileNotFoundError):
        pass

    return []


def write_cmake_project_ver(project_dir, version_str):
    """Write <project_dir>/.pio/ota_project_ver.cmake with set(PROJECT_VER ...).

    ESP-IDF's project.cmake reads PROJECT_VER before project(...) to populate
    esp_app_desc_t.version in the compiled firmware binary. Writing only when
    content changes preserves fast incremental CMake/Ninja builds.
    """
    pio_dir = os.path.join(project_dir, ".pio")
    os.makedirs(pio_dir, exist_ok=True)
    cmake_path = os.path.join(pio_dir, "ota_project_ver.cmake")
    content = (
        "# Auto-generated by scripts/inject_version.py — do not edit\n"
        f'set(PROJECT_VER "{version_str}")\n'
    )
    try:
        with open(cmake_path, "r", encoding="utf-8") as fh:
            if fh.read() == content:
                return cmake_path
    except OSError:
        pass
    with open(cmake_path, "w", encoding="utf-8") as fh:
        fh.write(content)
    return cmake_path


def inject_version():
    """Read all git tags on HEAD, select the highest SemVer, inject build flags."""

    # Defaults for untagged / no-git builds
    default_ver = semver_tags.Version(0, 0, 1, "stable", 0)
    selected_ver = default_ver

    tags = _get_tags_on_head()

    if not tags:
        # Emit on both stdout (captured by PlatformIO build log) and stderr
        # (visible in agent terminal / CI output) so neither path is silent.
        _no_tag_warning = (
            "[inject_version] \u26a0\ufe0f  NO GIT TAGS FOUND in repository history. "
            "Version will default to 0.0.1. "
            "This build MUST NOT be released — tag HEAD with a SemVer tag "
            "(e.g. 'git tag v0.1.0') before building for release."
        )
        print(_no_tag_warning)
        print(_no_tag_warning, file=sys.stderr)
    else:
        parsed = []
        for tag in tags:
            if semver_tags.is_semver_candidate(tag):
                try:
                    ver = semver_tags.parse_tag_strict(tag)
                except ValueError as exc:
                    _fail_build(f"Invalid or out-of-range SemVer tag on HEAD '{tag}': {exc}")
                parsed.append((ver, tag))
            else:
                print(f"[inject_version] Skipping non-SemVer tag: '{tag}'")

        if not parsed:
            print(
                f"[inject_version] {len(tags)} tag(s) on HEAD but none match "
                f"SemVer — using defaults (0.0.1)"
            )
        else:
            parsed.sort(key=lambda x: x[0].key, reverse=True)
            selected_ver, best_tag = parsed[0]
            if len(parsed) > 1:
                others = ", ".join(t for _, t in parsed[1:])
                print(
                    f"[inject_version] {len(parsed)} SemVer tags on HEAD — "
                    f"selected highest: '{best_tag}' (ignored: {others})"
                )
            else:
                print(f"[inject_version] Detected git tag: {best_tag}")

    major = selected_ver.major
    minor = selected_ver.minor
    patch = selected_ver.patch
    channel = selected_ver.channel_rank
    pre_num = selected_ver.pre
    full_version_str = selected_ver.without_v

    print(
        f"[inject_version] Building version: {full_version_str} (channel={channel})"
    )

    # Strip any pre-existing version flags, then inject ours
    flags = env.get("BUILD_FLAGS", [])
    filtered = [
        f for f in flags
        if not any(
            f.startswith(prefix)
            for prefix in [
                "-DVERSION_MAJOR=",
                "-DVERSION_MINOR=",
                "-DVERSION_PATCH=",
                "-DVERSION_CHANNEL=",
                "-DVERSION_PRE_NUM=",
                "-DBUILD_VERSION=",
                "-DMAX_OTA_BOARDS=",
                "-DAPP_FOUNDATION_VERSION=",  # Legacy — remove if present
            ]
        )
    ]

    project_dir = ""
    if env is not None:
        try:
            project_dir = env.subst("$PROJECT_DIR")
        except Exception:
            project_dir = ""
    if not project_dir:
        project_dir = os.getcwd()

    board_count = _count_ota_boards(project_dir)
    filtered.extend([
        f"-DVERSION_MAJOR={major}",
        f"-DVERSION_MINOR={minor}",
        f"-DVERSION_PATCH={patch}",
        f"-DVERSION_CHANNEL={channel}",
        f"-DVERSION_PRE_NUM={pre_num}",
        f'-DBUILD_VERSION=\\"{full_version_str}\\"',
        f"-DMAX_OTA_BOARDS={board_count}",
    ])

    env.Replace(BUILD_FLAGS=filtered)

    # Write .pio/ota_project_ver.cmake so ESP-IDF CMake's esp_app_desc.c picks
    # up PROJECT_VER == BUILD_VERSION before include(project.cmake).
    write_cmake_project_ver(project_dir, full_version_str)

    # Also set PROJECT_VER for SCons C/C++ files.
    env.Append(CPPDEFINES=[("PROJECT_VER", f'\\"{full_version_str}\\"')])


if env is not None:
    inject_version()

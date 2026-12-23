"""
ESP32 App Foundation (c) 2026 CB Labs

Module: scripts/tests/test_deploy_release.py
Description: Hermetic pytest suite for scripts/deploy_release.py.

    Run: python3 -m pytest scripts/tests
"""

import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, SCRIPTS)

import deploy_release as dr  # noqa: E402
import generate_manifest as gm  # noqa: E402


RELEASES_SLUG = "cblabs-org/esp32-app-foundation-releases"
SOURCE_SLUG = "legacy-owner/esp32-app-foundation"


def _init_git_repo(repo_path, origin_url=None):
    """Initialize a temporary git repo with an optional origin remote."""
    repo_path.mkdir(parents=True, exist_ok=True)
    subprocess.run(["git", "init", "-q"], cwd=repo_path, check=True, capture_output=True)
    if origin_url is not None:
        subprocess.run(
            ["git", "remote", "add", "origin", origin_url],
            cwd=repo_path,
            check=True,
            capture_output=True,
        )
    return repo_path


def _make_assets(owner_repo, tag, boards=None):
    """Build board asset entries matching deploy_release.py's manifest schema."""
    boards = boards or dr.BOARDS
    base_url = f"https://github.com/{owner_repo}/releases/download/{tag}"
    return [
        {
            "board": board,
            "firmwareUrl": f"{base_url}/firmware-{board}.bin",
            "signatureUrl": f"{base_url}/firmware-{board}.bin.sig",
        }
        for board in boards
    ]


def _block_gh_only():
    """Return a subprocess.run wrapper that passes git commands through and fails gh."""
    real_run = subprocess.run

    def wrapped(cmd, *args, **kwargs):
        if cmd and cmd[0] == "gh":
            raise subprocess.CalledProcessError(1, cmd, stderr="gh disabled in test")
        return real_run(cmd, *args, **kwargs)

    return wrapped


# --- parse_github_slug ---


@pytest.mark.parametrize(
    ("remote_url", "expected"),
    [
        ("https://github.com/owner/repo", "owner/repo"),
        ("https://github.com/owner/repo.git", "owner/repo"),
        ("https://github.com/owner/repo/", "owner/repo"),
        ("https://github.com/owner/repo.git/", "owner/repo"),
        ("https://x-access-token@github.com/owner/repo.git", "owner/repo"),
        ("http://github.com/owner/repo.git", "owner/repo"),
        ("https://github.com/owner/my.repo.git", "owner/my.repo"),
        ("git@github.com:owner/repo.git", "owner/repo"),
        ("git@github.com:owner/repo", "owner/repo"),
        ("git@github.com:owner/my.repo.git", "owner/my.repo"),
        ("ssh://git@github.com/owner/repo.git", "owner/repo"),
        ("ssh://git@github.com/owner/repo", "owner/repo"),
        ("  ssh://git@github.com/cblabs-org/esp32-app-foundation-releases.git  ", RELEASES_SLUG),
    ],
)
def test_parse_github_slug_valid_urls(remote_url, expected):
    assert dr.parse_github_slug(remote_url) == expected


@pytest.mark.parametrize(
    "remote_url",
    [
        None,
        "",
        "   ",
        "https://gitlab.com/owner/repo.git",
        "git@bitbucket.org:owner/repo.git",
        "ssh://git@gitlab.com/owner/repo.git",
        "https://github.com.evil.com/owner/repo.git",
        "/local/path/to/repo",
        "https://github.com/owner",
        "https://github.com/owner/repo/extra",
        "git@github.com:owner",
        "git@github.com:owner/repo/extra",
        "https://github.com/owner/.git",
        "https://github.com/owner/repo?tab=readme",
    ],
)
def test_parse_github_slug_rejects_invalid_and_non_github_urls(remote_url):
    assert dr.parse_github_slug(remote_url) is None


# --- get_repo_slug ---


def test_get_repo_slug_explicit_target_overrides_releases_dir_and_cwd(tmp_path, monkeypatch):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    releases = _init_git_repo(source / "releases", f"https://github.com/{RELEASES_SLUG}.git")
    monkeypatch.chdir(source)

    def fail_run(*args, **kwargs):
        raise AssertionError("subprocess.run should not be called when --repo is provided")

    monkeypatch.setattr(dr.subprocess, "run", fail_run)
    assert dr.get_repo_slug("  cblabs-org/custom-override  ", releases_dir=str(releases)) == (
        "cblabs-org/custom-override"
    )


@pytest.mark.parametrize(
    "releases_origin",
    [
        f"https://github.com/{RELEASES_SLUG}.git",
        f"git@github.com:{RELEASES_SLUG}.git",
    ],
)
def test_get_repo_slug_split_repo_infers_from_releases_dir(tmp_path, monkeypatch, releases_origin):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    releases = _init_git_repo(source / "releases", releases_origin)
    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())

    assert dr.get_repo_slug(releases_dir=str(releases)) == RELEASES_SLUG


def test_get_repo_slug_single_repo_falls_back_to_cwd(tmp_path, monkeypatch):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    plain_dir = tmp_path / "plain-dir"
    plain_dir.mkdir()
    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())

    assert dr.get_repo_slug(releases_dir=None) == SOURCE_SLUG
    assert dr.get_repo_slug(releases_dir=str(plain_dir)) == SOURCE_SLUG


def test_get_repo_slug_gh_fallback_uses_releases_dir_cwd(tmp_path, monkeypatch):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    releases = _init_git_repo(source / "releases", "https://gitlab.com/internal/releases.git")
    monkeypatch.chdir(source)

    gh_cwds = []

    def fake_run(cmd, *args, **kwargs):
        if cmd[0] == "git":
            return subprocess.CompletedProcess(
                cmd, 0, stdout="https://gitlab.com/internal/releases.git\n", stderr=""
            )
        if cmd[0] == "gh":
            gh_cwds.append(kwargs.get("cwd"))
            return subprocess.CompletedProcess(cmd, 0, stdout=f"{RELEASES_SLUG}\n", stderr="")
        raise AssertionError(f"Unexpected command: {cmd}")

    monkeypatch.setattr(dr.subprocess, "run", fake_run)
    assert dr.get_repo_slug(releases_dir=str(releases)) == RELEASES_SLUG
    assert gh_cwds == [str(releases)]


def test_get_repo_slug_split_repo_failure_does_not_leak_cwd_slug(tmp_path, monkeypatch, capsys):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    releases = _init_git_repo(source / "releases", "https://gitlab.com/internal/releases.git")
    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())

    assert dr.get_repo_slug(releases_dir=str(releases)) == "UNKNOWN/REPO"
    assert "Could not determine repo slug" in capsys.readouterr().err


def test_get_repo_slug_returns_unknown_when_git_and_gh_fail(tmp_path, monkeypatch, capsys):
    empty_dir = tmp_path / "empty"
    empty_dir.mkdir()
    monkeypatch.chdir(empty_dir)

    def fail_all(cmd, *args, **kwargs):
        raise subprocess.CalledProcessError(1, cmd, stderr="failed")

    monkeypatch.setattr(dr.subprocess, "run", fail_all)
    assert dr.get_repo_slug() == "UNKNOWN/REPO"
    assert "Could not determine repo slug" in capsys.readouterr().err


# --- apply_risk_floor ---


def test_apply_risk_floor_prunes_subfloor_and_upgrades_eligible_channels(capsys):
    manifest = {
        "manifestVersion": 1,
        "channels": {
            "stable": {
                "version": "v0.0.12-dev.9",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-dev.9"),
            },
            "rc": {
                "version": "not-semver",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-rc.1"),
            },
            "beta": {
                "version": "v1.0.0-beta.1",
                "securityVersion": 2,
                "assets": _make_assets(RELEASES_SLUG, "v1.0.0-beta.1"),
            },
            "dev": {
                "version": "v0.0.12-beta.1",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-beta.1"),
            },
        },
    }

    updated = dr.apply_risk_floor(manifest, "v1.0.0-beta.1", repo_slug=RELEASES_SLUG)
    out = capsys.readouterr().out

    assert "stable" not in updated["channels"]
    assert "rc" not in updated["channels"]
    assert "Pruning invalid channel 'stable'" in out
    assert updated["channels"]["beta"]["version"] == "v1.0.0-beta.1"
    assert updated["channels"]["dev"]["version"] == "v1.0.0-beta.1"
    assert updated["channels"]["dev"]["securityVersion"] == 2
    assert "legacy-owner" not in json.dumps(updated)
    assert updated["channels"]["dev"]["assets"] == updated["channels"]["beta"]["assets"]
    assert updated["channels"]["dev"]["assets"][0] is not updated["channels"]["beta"]["assets"][0]


def test_apply_risk_floor_prunes_subfloor_beta_entry():
    manifest = {
        "manifestVersion": 1,
        "channels": {
            "beta": {
                "version": "v0.0.12-dev.5",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-dev.5"),
            },
            "dev": {
                "version": "v1.0.0-dev.1",
                "securityVersion": 1,
                "assets": _make_assets(RELEASES_SLUG, "v1.0.0-dev.1"),
            },
        },
    }

    updated = dr.apply_risk_floor(manifest, "v1.0.0-dev.1", repo_slug=RELEASES_SLUG)
    assert "beta" not in updated["channels"]
    assert updated["channels"]["dev"]["version"] == "v1.0.0-dev.1"


def test_apply_risk_floor_preserves_valid_stable_and_normalizes_asset_urls():
    manifest = {
        "manifestVersion": 1,
        "channels": {
            "stable": {
                "version": "v1.0.0",
                "securityVersion": 1,
                "assets": _make_assets("legacy-owner/old-releases", "v1.0.0", boards=["esp32s3nano"]),
            },
            "beta": {
                "version": "v1.1.0-beta.1",
                "securityVersion": 1,
                "assets": _make_assets(RELEASES_SLUG, "v1.1.0-beta.1"),
            },
        },
    }

    updated = dr.apply_risk_floor(manifest, "v1.1.0-beta.1", repo_slug=RELEASES_SLUG)
    stable = updated["channels"]["stable"]
    assert stable["version"] == "v1.0.0"
    assert stable["assets"] == [
        {
            "board": "esp32s3nano",
            "firmwareUrl": (
                f"https://github.com/{RELEASES_SLUG}/releases/download/v1.0.0/firmware-esp32s3nano.bin"
            ),
            "signatureUrl": (
                f"https://github.com/{RELEASES_SLUG}/releases/download/v1.0.0/firmware-esp32s3nano.bin.sig"
            ),
        }
    ]


@pytest.mark.parametrize("repo_slug", [None, "UNKNOWN/REPO"])
def test_apply_risk_floor_leaves_urls_untouched_when_repo_slug_unknown(repo_slug):
    original_url = "https://github.com/legacy-owner/old-releases/releases/download/v1.0.0/firmware-esp32s3nano.bin"
    manifest = {
        "manifestVersion": 1,
        "channels": {
            "stable": {
                "version": "v1.0.0",
                "securityVersion": 1,
                "assets": [
                    {
                        "board": "esp32s3nano",
                        "firmwareUrl": original_url,
                        "signatureUrl": f"{original_url}.sig",
                    }
                ],
            },
        },
    }

    updated = dr.apply_risk_floor(manifest, "v1.1.0-beta.1", repo_slug=repo_slug)
    assert updated["channels"]["stable"]["assets"][0]["firmwareUrl"] == original_url


def test_apply_risk_floor_rejects_unparseable_new_version():
    manifest = {"manifestVersion": 1, "channels": {"stable": {"version": "v1.0.0"}}}
    with pytest.raises(ValueError, match="Invalid SemVer tag"):
        dr.apply_risk_floor(manifest, "not-a-tag", repo_slug=RELEASES_SLUG)


def test_apply_risk_floor_prunes_unknown_channel_key(capsys):
    manifest = {
        "manifestVersion": 1,
        "channels": {
            "alpha": {"version": "v1.0.0-dev.1"},
            "stable": {"version": "v1.0.0"},
        },
    }
    updated = dr.apply_risk_floor(manifest, "v1.0.1", repo_slug=RELEASES_SLUG)
    assert "alpha" not in updated["channels"]
    assert "unknown channel name" in capsys.readouterr().out


def test_parse_channel_and_floor_fail_loudly_on_unknown_input():
    with pytest.raises(ValueError, match="Invalid SemVer tag"):
        dr.parse_channel("v1.0.0-alpha.1")
    with pytest.raises(ValueError, match="Invalid SemVer tag"):
        dr.parse_channel("not-a-tag")
    with pytest.raises(ValueError, match="Unknown release channel"):
        dr.channel_stability_floor("alpha")


# --- update_manifest(..., dry_run=True) ---


def test_update_manifest_dry_run_prunes_normalizes_and_leaves_disk_untouched(
    tmp_path, monkeypatch, capsys
):
    seed_manifest = {
        "manifestVersion": 1,
        "manifestUrl": f"https://raw.githubusercontent.com/{SOURCE_SLUG}/main/manifest.json",
        "channels": {
            "stable": {
                "version": "v0.0.12-dev.9",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-dev.9"),
            },
            "beta": {
                "version": "v0.0.12-beta.1",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-beta.1"),
            },
            "dev": {
                "version": "v0.0.12-beta.1",
                "securityVersion": 1,
                "assets": _make_assets(SOURCE_SLUG, "v0.0.12-beta.1"),
            },
        },
    }
    manifest_path = tmp_path / "manifest.json"
    original_bytes = json.dumps(seed_manifest, indent=2) + "\n"
    manifest_path.write_text(original_bytes, encoding="utf-8")

    def fail_run(*args, **kwargs):
        raise AssertionError("subprocess.run must not be called during update_manifest dry-run")

    monkeypatch.setattr(dr.subprocess, "run", fail_run)
    monkeypatch.setattr(dr, "ARTIFACTS_DIR", str(tmp_path / "empty-artifacts"))

    dr.update_manifest(
        tag="v1.0.0-beta.1",
        repo_slug=RELEASES_SLUG,
        private_key="unused-key.pem",
        releases_dir=str(tmp_path),
        dry_run=True,
    )

    assert manifest_path.read_text(encoding="utf-8") == original_bytes
    assert not (tmp_path / "manifest.json.sig").exists()

    stdout = capsys.readouterr().out
    marker = "  Manifest preview:\n"
    assert marker in stdout
    preview_json = stdout.split(marker, 1)[1].split("\n  Signing manifest...", 1)[0]
    preview = json.loads(preview_json)

    assert preview["manifestUrl"] == f"https://raw.githubusercontent.com/{RELEASES_SLUG}/main/manifest.json"
    assert "stable" not in preview["channels"]
    assert preview["channels"]["beta"]["version"] == "v1.0.0-beta.1"
    assert preview["channels"]["dev"]["version"] == "v1.0.0-beta.1"
    assert "legacy-owner" not in json.dumps(preview)
    for ch_name in ("beta", "dev"):
        assert preview["channels"][ch_name]["assets"] == _make_assets(RELEASES_SLUG, "v1.0.0-beta.1")


# --- main() split-repo target_repo wiring ---


def test_main_split_repo_omitted_repo_propagates_inferred_slug_to_release_and_manifest(
    tmp_path, monkeypatch
):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    releases = _init_git_repo(source / "releases", f"https://github.com/{RELEASES_SLUG}.git")
    key_file = tmp_path / "key.pem"
    key_file.write_text("dummy", encoding="utf-8")

    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "deploy_release.py",
            "--tag",
            "v1.0.0-beta.1",
            "--local",
            "--private-key",
            str(key_file),
            "--dry-run",
        ],
    )

    call_order = []
    real_resolve = dr.resolve_releases_dir
    real_get_slug = dr.get_repo_slug
    recorded = {}

    def spy_resolve(explicit_dir=None):
        call_order.append("resolve_releases_dir")
        return real_resolve(explicit_dir)

    def spy_get_slug(target_repo=None, releases_dir=None):
        call_order.append(("get_repo_slug", target_repo, releases_dir))
        return real_get_slug(target_repo, releases_dir=releases_dir)

    monkeypatch.setattr(dr, "resolve_releases_dir", spy_resolve)
    monkeypatch.setattr(dr, "get_repo_slug", spy_get_slug)
    monkeypatch.setattr(dr, "preflight_gates", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "check_prerequisites", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "ensure_tag_on_head", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "collect_local_binaries", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "sign_firmware", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "generate_hashes", lambda *a, **kw: None)
    monkeypatch.setattr(
        dr,
        "create_release",
        lambda tag, dry_run, target_repo=None: recorded.setdefault(
            "create_release", (tag, dry_run, target_repo)
        ),
    )
    monkeypatch.setattr(
        dr,
        "update_manifest",
        lambda **kw: recorded.setdefault("update_manifest", kw),
    )

    dr.main()

    assert call_order[0] == "resolve_releases_dir"
    assert call_order[1] == ("get_repo_slug", None, str(releases.resolve()))
    assert recorded["create_release"] == ("v1.0.0-beta.1", True, RELEASES_SLUG)
    assert recorded["update_manifest"]["repo_slug"] == RELEASES_SLUG
    assert recorded["update_manifest"]["releases_dir"] == str(releases.resolve())


def test_main_sign_only_skips_resolve_releases_dir(tmp_path, monkeypatch):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    _init_git_repo(source / "releases", f"https://github.com/{RELEASES_SLUG}.git")
    key_file = tmp_path / "key.pem"
    key_file.write_text("dummy", encoding="utf-8")

    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "deploy_release.py",
            "--tag",
            "v1.0.0-beta.1",
            "--local",
            "--private-key",
            str(key_file),
            "--sign-only",
            "--dry-run",
        ],
    )

    def fail_resolve(*args, **kwargs):
        raise AssertionError("resolve_releases_dir should not be called in --sign-only mode")

    seen = {}

    def spy_get_slug(target_repo=None, releases_dir=None):
        seen["slug_args"] = (target_repo, releases_dir)
        return SOURCE_SLUG

    monkeypatch.setattr(dr, "resolve_releases_dir", fail_resolve)
    monkeypatch.setattr(dr, "get_repo_slug", spy_get_slug)
    monkeypatch.setattr(dr, "preflight_gates", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "check_prerequisites", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "ensure_tag_on_head", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "collect_local_binaries", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "sign_firmware", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "generate_hashes", lambda *a, **kw: None)

    dr.main()
    assert seen["slug_args"] == (None, None)


# --- Helpers for committed git repos and staged binaries ---


def _init_committed_git_repo(repo_path, origin_url=None):
    """Initialize a temp git repo with an initial commit so HEAD and tags exist."""
    _init_git_repo(repo_path, origin_url=origin_url)
    subprocess.run(
        ["git", "config", "user.email", "test@example.com"],
        cwd=repo_path, check=True, capture_output=True,
    )
    subprocess.run(
        ["git", "config", "user.name", "Test Runner"],
        cwd=repo_path, check=True, capture_output=True,
    )
    (repo_path / "README.txt").write_text("seed\n", encoding="utf-8")
    subprocess.run(["git", "add", "README.txt"], cwd=repo_path, check=True, capture_output=True)
    subprocess.run(
        ["git", "commit", "-q", "-m", "init"],
        cwd=repo_path, check=True, capture_output=True,
    )
    return repo_path


def _stage_binaries(artifacts_dir, boards, payload_map=None):
    """Create dummy firmware-{board}.bin files and return {board: (size, sha256)}."""
    artifacts_dir.mkdir(parents=True, exist_ok=True)
    expected = {}
    for idx, board in enumerate(boards):
        data = (
            payload_map[board]
            if payload_map and board in payload_map
            else f"firmware-payload-{board}-{idx}".encode("utf-8")
        )
        bin_path = artifacts_dir / f"firmware-{board}.bin"
        bin_path.write_bytes(data)
        expected[board] = (len(data), hashlib.sha256(data).hexdigest())
    return expected


# --- Board selection & platformio.ini auto-detection ---


def test_detect_boards_from_platformio_comma_and_multiline_with_comments(tmp_path):
    ini = tmp_path / "platformio.ini"
    ini.write_text(
        "[platformio]\n"
        "; commented_env = bogus\n"
        "default_envs =\n"
        "    ex3-waveshare-nano ; primary target\n"
        "    esp32dev, custom-s3 # inline comment\n"
        "    ; ignored-board\n"
        "    # another-ignored\n",
        encoding="utf-8",
    )
    assert gm.detect_boards_from_platformio(str(ini)) == [
        "ex3-waveshare-nano",
        "esp32dev",
        "custom-s3",
    ]


def test_detect_boards_from_platformio_fallbacks(tmp_path):
    assert gm.detect_boards_from_platformio(str(tmp_path / "missing.ini")) == dr.DEFAULT_BOARDS

    empty_ini = tmp_path / "empty.ini"
    empty_ini.write_text("[env:custom]\nboard = esp32dev\n", encoding="utf-8")
    assert gm.detect_boards_from_platformio(str(empty_ini)) == dr.DEFAULT_BOARDS

    blank_envs = tmp_path / "blank.ini"
    blank_envs.write_text("[platformio]\ndefault_envs =   ; none\n", encoding="utf-8")
    assert gm.detect_boards_from_platformio(str(blank_envs)) == dr.DEFAULT_BOARDS


def test_resolve_boards_override_auto_and_empty_rejection(tmp_path, capsys):
    ini = tmp_path / "platformio.ini"
    ini.write_text("[platformio]\ndefault_envs = ex3-waveshare-nano\n", encoding="utf-8")

    assert dr.resolve_boards(None, str(ini)) == ["ex3-waveshare-nano"]
    assert dr.resolve_boards("board-a, board-b , board-c", str(ini)) == [
        "board-a",
        "board-b",
        "board-c",
    ]

    with pytest.raises(SystemExit) as exc_info:
        dr.resolve_boards(" ,  ", str(ini))
    assert exc_info.value.code == 1
    assert "ERROR:" in capsys.readouterr().err


# --- Security version auto-extraction & --security-version ---


def test_detect_security_version_from_platformio(tmp_path):
    ini = tmp_path / "platformio.ini"
    ini.write_text(
        "[env:base]\n"
        "build_flags =\n"
        "    ; -DSECURITY_VERSION=99\n"
        "    # -DSECURITY_VERSION=88\n"
        "    -DMY_SECURITY_VERSION=77\n"
        "    -DSECURITY_VERSION=2 ; -DSECURITY_VERSION=66\n"
        "[env:board_b]\n"
        "build_flags =\n"
        "    ${env:base.build_flags}\n"
        "    -D SECURITY_VERSION=4 # bumped\n",
        encoding="utf-8",
    )
    assert gm.detect_security_version_from_platformio(str(ini)) == 4


def test_detect_security_version_fallbacks(tmp_path):
    assert gm.detect_security_version_from_platformio(str(tmp_path / "missing.ini")) == 0

    no_flag = tmp_path / "no_flag.ini"
    no_flag.write_text("[env:base]\nbuild_flags = -DCORE_DEBUG_LEVEL=3\n", encoding="utf-8")
    assert gm.detect_security_version_from_platformio(str(no_flag)) == 0

    commented = tmp_path / "commented.ini"
    commented.write_text("[env:base]\nbuild_flags =\n    ; -DSECURITY_VERSION=5\n", encoding="utf-8")
    assert gm.detect_security_version_from_platformio(str(commented)) == 0


def test_resolve_security_version_validation_and_auto(tmp_path, capsys):
    ini = tmp_path / "platformio.ini"
    ini.write_text("[env:base]\nbuild_flags = -DSECURITY_VERSION=3\n", encoding="utf-8")

    assert dr.resolve_security_version(None, str(ini)) == 3
    assert dr.resolve_security_version(0, str(ini)) == 0
    assert dr.resolve_security_version(7, str(ini)) == 7

    with pytest.raises(SystemExit) as exc_info:
        dr.resolve_security_version(-1, str(ini))
    assert exc_info.value.code == 1
    assert "ERROR:" in capsys.readouterr().err


# --- generate_hashes() using Python hashlib.sha256 ---


def test_generate_hashes_uses_hashlib_without_subprocess(tmp_path, monkeypatch):
    artifacts_dir = tmp_path / "release"
    boards = ["ex3-waveshare-nano", "esp32dev"]
    expected = _stage_binaries(artifacts_dir, boards)

    def fail_subprocess(*args, **kwargs):
        raise AssertionError("subprocess.run must NOT be called by generate_hashes()")

    monkeypatch.setattr(dr.subprocess, "run", fail_subprocess)

    dr.generate_hashes(dry_run=False, boards=boards, artifacts_dir=str(artifacts_dir))

    for board in boards:
        _, digest = expected[board]
        sha_path = artifacts_dir / f"firmware-{board}.bin.sha256"
        assert sha_path.is_file()
        assert sha_path.read_text(encoding="utf-8") == f"{digest}  firmware-{board}.bin\n"


def test_generate_hashes_fails_closed_when_binary_missing(tmp_path, capsys):
    artifacts_dir = tmp_path / "release"
    artifacts_dir.mkdir()
    with pytest.raises(SystemExit) as exc_info:
        dr.generate_hashes(dry_run=False, boards=["ex3-waveshare-nano"], artifacts_dir=str(artifacts_dir))
    assert exc_info.value.code == 1
    assert "ERROR:" in capsys.readouterr().err


# --- update_manifest() size, sha256, securityVersion, dry-run & live ---


def test_update_manifest_dry_run_includes_size_and_sha256_when_binaries_staged(
    tmp_path, monkeypatch, capsys
):
    artifacts_dir = tmp_path / "release"
    releases_dir = tmp_path / "releases"
    releases_dir.mkdir()
    boards = ["ex3-waveshare-nano"]
    expected = _stage_binaries(artifacts_dir, boards)

    def fail_run(*args, **kwargs):
        raise AssertionError("subprocess.run must not be called during update_manifest dry-run")

    monkeypatch.setattr(dr.subprocess, "run", fail_run)

    dr.update_manifest(
        tag="v2.0.0-beta.1",
        repo_slug=RELEASES_SLUG,
        private_key="unused.pem",
        releases_dir=str(releases_dir),
        dry_run=True,
        boards=boards,
        security_version=5,
        artifacts_dir=str(artifacts_dir),
    )

    stdout = capsys.readouterr().out
    marker = "  Manifest preview:\n"
    preview_json = stdout.split(marker, 1)[1].split("\n  Signing manifest...", 1)[0]
    preview = json.loads(preview_json)

    beta = preview["channels"]["beta"]
    assert beta["securityVersion"] == 5
    assert len(beta["assets"]) == 1
    asset = beta["assets"][0]
    size, digest = expected["ex3-waveshare-nano"]
    assert asset["board"] == "ex3-waveshare-nano"
    assert asset["size"] == size
    assert asset["sha256"] == digest
    assert len(asset["sha256"]) == 64


def test_update_manifest_live_writes_size_sha256_security_version_and_promotes_floor(
    tmp_path, monkeypatch
):
    artifacts_dir = tmp_path / "release"
    releases_dir = tmp_path / "releases"
    releases_dir.mkdir()
    boards = ["ex3-waveshare-nano", "esp32s3nano"]
    expected = _stage_binaries(artifacts_dir, boards)

    # Seed an older dev channel to verify risk-floor promotion preserves securityVersion & assets
    seed = {
        "manifestVersion": 1,
        "channels": {
            "dev": {
                "version": "v1.0.0-dev.1",
                "securityVersion": 1,
                "assets": _make_assets(RELEASES_SLUG, "v1.0.0-dev.1", boards=boards),
            }
        },
    }
    (releases_dir / "manifest.json").write_text(json.dumps(seed), encoding="utf-8")

    recorded_cmds = []

    def fake_run(cmd, *args, **kwargs):
        recorded_cmds.append(cmd)
        if cmd[0] == "openssl":
            out_idx = cmd.index("-out") + 1
            with open(cmd[out_idx], "wb") as f:
                f.write(b"fake-signature")
        return subprocess.CompletedProcess(cmd, 0, stdout="deadbeef123456\n", stderr="")

    monkeypatch.setattr(dr.subprocess, "run", fake_run)

    dr.update_manifest(
        tag="v1.1.0-beta.2",
        repo_slug=RELEASES_SLUG,
        private_key=str(tmp_path / "key.pem"),
        releases_dir=str(releases_dir),
        dry_run=False,
        boards=boards,
        security_version=4,
        artifacts_dir=str(artifacts_dir),
    )

    written = json.loads((releases_dir / "manifest.json").read_text(encoding="utf-8"))
    assert written["manifestVersion"] == 1
    assert written["manifestUrl"] == f"https://raw.githubusercontent.com/{RELEASES_SLUG}/main/manifest.json"
    for ch in ("beta", "dev"):
        entry = written["channels"][ch]
        assert entry["version"] == "v1.1.0-beta.2"
        assert entry["securityVersion"] == 4
        assert len(entry["assets"]) == 2
        for asset in entry["assets"]:
            size, digest = expected[asset["board"]]
            assert asset["size"] == size
            assert asset["sha256"] == digest
    assert (releases_dir / "manifest.json.sig").is_file()
    assert any(cmd[:3] == ["git", "-C", str(releases_dir)] and "commit" in cmd for cmd in recorded_cmds)


def test_update_manifest_live_fails_closed_on_missing_binary(tmp_path, monkeypatch, capsys):
    artifacts_dir = tmp_path / "release"
    artifacts_dir.mkdir()
    releases_dir = tmp_path / "releases"
    releases_dir.mkdir()

    monkeypatch.setattr(
        dr.subprocess,
        "run",
        lambda cmd, *a, **kw: subprocess.CompletedProcess(cmd, 0, stdout="", stderr=""),
    )

    with pytest.raises(SystemExit) as exc_info:
        dr.update_manifest(
            tag="v1.1.0",
            repo_slug=RELEASES_SLUG,
            private_key="key.pem",
            releases_dir=str(releases_dir),
            dry_run=False,
            boards=["missing-board"],
            security_version=1,
            artifacts_dir=str(artifacts_dir),
        )
    assert exc_info.value.code == 1
    assert "ERROR:" in capsys.readouterr().err


# --- resolve_tag() and preflight_gates() multi-tag HEAD handling ---


def test_resolve_tag_and_preflight_gates_multi_tag_head(tmp_path, monkeypatch, capsys):
    repo = _init_committed_git_repo(tmp_path / "repo")
    monkeypatch.chdir(repo)

    for tag_name in ("non-semver-marker", "v1.0.0-beta.5", "v1.0.0-rc.1", "v1.0.0"):
        subprocess.run(["git", "tag", tag_name], cwd=repo, check=True, capture_output=True)

    # Highest SemVer tag wins deterministically
    assert dr.resolve_tag(None) == "v1.0.0"

    # Any tag pointing at HEAD passes Gate 2
    dr.preflight_gates("v1.0.0-beta.5", dry_run=False, check_clean=True, check_tag=True)
    dr.preflight_gates("v1.0.0-rc.1", dry_run=False, check_clean=False, check_tag=True)
    dr.preflight_gates("v1.0.0", dry_run=False, check_clean=False, check_tag=True)

    # Absent tag fails closed in live mode and warns in dry-run mode
    with pytest.raises(SystemExit) as exc_info:
        dr.preflight_gates("v9.9.9", dry_run=False, check_clean=False, check_tag=True)
    assert exc_info.value.code == 1
    assert "do not include 'v9.9.9'" in capsys.readouterr().err

    dr.preflight_gates("v9.9.9", dry_run=True, check_clean=False, check_tag=True)
    assert "WARNING:" in capsys.readouterr().out


def test_resolve_tag_deterministic_tiebreak_and_prerelease_order(tmp_path, monkeypatch):
    repo = _init_committed_git_repo(tmp_path / "repo")
    monkeypatch.chdir(repo)

    for tag_name in ("v1.0.0-dev.9", "v1.0.0-beta.1", "v1.0.0-rc.2"):
        subprocess.run(["git", "tag", tag_name], cwd=repo, check=True, capture_output=True)

    assert dr.resolve_tag(None) == "v1.0.0-rc.2"


def test_preflight_gates_dirty_tree_and_split_flags(tmp_path, monkeypatch, capsys):
    repo = _init_committed_git_repo(tmp_path / "repo")
    monkeypatch.chdir(repo)

    # Untagged clean repo passes check_clean=True, check_tag=False
    dr.preflight_gates("v1.0.0", dry_run=False, check_clean=True, check_tag=False)

    # Untagged clean repo fails check_clean=False, check_tag=True in live mode
    with pytest.raises(SystemExit) as exc_info:
        dr.preflight_gates("v1.0.0", dry_run=False, check_clean=False, check_tag=True)
    assert exc_info.value.code == 1
    assert "HEAD has no tag" in capsys.readouterr().err

    # Dirty tree aborts check_clean=True in live mode, warns in dry-run
    (repo / "dirty.txt").write_text("untracked\n", encoding="utf-8")
    with pytest.raises(SystemExit) as exc_info:
        dr.preflight_gates("v1.0.0", dry_run=False, check_clean=True, check_tag=False)
    assert exc_info.value.code == 1
    assert "Working tree is dirty" in capsys.readouterr().err

    dr.preflight_gates("v1.0.0", dry_run=True, check_clean=True, check_tag=False)
    assert "WARNING: Working tree is dirty" in capsys.readouterr().out


# --- main() execution ordering & --boards / --security-version flow ---


def test_main_execution_order_and_consumer_flags_flow(tmp_path, monkeypatch):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    releases = _init_git_repo(source / "releases", f"https://github.com/{RELEASES_SLUG}.git")
    key_file = tmp_path / "key.pem"
    key_file.write_text("dummy", encoding="utf-8")

    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "deploy_release.py",
            "--tag", "v2.1.0",
            "--local", "--build",
            "--boards", "ex3-waveshare-nano,esp32dev",
            "--security-version", "6",
            "--private-key", str(key_file),
            "--dry-run",
        ],
    )

    events = []
    monkeypatch.setattr(
        dr, "preflight_gates",
        lambda tag, dry_run, check_clean=True, check_tag=True: events.append(
            ("preflight_gates", check_clean, check_tag)
        ),
    )
    monkeypatch.setattr(
        dr, "check_prerequisites",
        lambda private_key, need_pio: events.append(("check_prerequisites", need_pio)),
    )
    monkeypatch.setattr(
        dr, "ensure_tag_on_head",
        lambda tag, dry_run: events.append(("ensure_tag_on_head", tag)),
    )
    monkeypatch.setattr(
        dr, "build_firmware",
        lambda dry_run, boards=None: events.append(("build_firmware", boards)),
    )
    monkeypatch.setattr(
        dr, "collect_local_binaries",
        lambda dry_run, boards=None: events.append(("collect_local_binaries", boards)),
    )
    monkeypatch.setattr(
        dr, "sign_firmware",
        lambda private_key, dry_run, boards=None: events.append(("sign_firmware", boards)),
    )
    monkeypatch.setattr(
        dr, "generate_hashes",
        lambda dry_run, boards=None, artifacts_dir=None: events.append(("generate_hashes", boards)),
    )
    monkeypatch.setattr(
        dr, "create_release",
        lambda tag, dry_run, target_repo=None: events.append(("create_release", tag, target_repo)),
    )
    monkeypatch.setattr(
        dr, "update_manifest",
        lambda **kw: events.append(("update_manifest", kw["boards"], kw["security_version"])),
    )

    dr.main()

    expected_boards = ["ex3-waveshare-nano", "esp32dev"]
    assert events == [
        ("preflight_gates", True, False),
        ("check_prerequisites", True),
        ("ensure_tag_on_head", "v2.1.0"),
        ("preflight_gates", False, True),
        ("build_firmware", expected_boards),
        ("collect_local_binaries", expected_boards),
        ("sign_firmware", expected_boards),
        ("generate_hashes", expected_boards),
        ("create_release", "v2.1.0", RELEASES_SLUG),
        ("update_manifest", expected_boards, 6),
    ]
    assert events[0][0] == "preflight_gates"
    assert releases.exists()


def test_main_auto_detects_boards_and_security_version_from_platformio(tmp_path, monkeypatch):
    source = _init_git_repo(tmp_path / "source", f"https://github.com/{SOURCE_SLUG}.git")
    _init_git_repo(source / "releases", f"https://github.com/{RELEASES_SLUG}.git")
    (source / "platformio.ini").write_text(
        "[platformio]\n"
        "default_envs = ex3-waveshare-nano\n"
        "[env:ex3-waveshare-nano]\n"
        "build_flags = -DSECURITY_VERSION=9\n",
        encoding="utf-8",
    )
    key_file = tmp_path / "key.pem"
    key_file.write_text("dummy", encoding="utf-8")

    monkeypatch.chdir(source)
    monkeypatch.setattr(dr.subprocess, "run", _block_gh_only())
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "deploy_release.py",
            "--tag", "v2.2.0",
            "--local",
            "--private-key", str(key_file),
            "--dry-run",
        ],
    )

    captured = {}
    monkeypatch.setattr(dr, "preflight_gates", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "check_prerequisites", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "ensure_tag_on_head", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "collect_local_binaries", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "sign_firmware", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "generate_hashes", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "create_release", lambda *a, **kw: None)
    monkeypatch.setattr(dr, "update_manifest", lambda **kw: captured.update(kw))

    dr.main()
    assert captured["boards"] == ["ex3-waveshare-nano"]
    assert captured["security_version"] == 9


# --- generate_manifest.py CLI smoke tests ---


def test_generate_manifest_cli_single_channel_autodetects_from_platformio(tmp_path, monkeypatch):
    (tmp_path / "platformio.ini").write_text(
        "[platformio]\n"
        "default_envs = ex3-waveshare-nano, custom-dev\n"
        "[env:base]\n"
        "build_flags = -DSECURITY_VERSION=3\n",
        encoding="utf-8",
    )
    fw_dir = tmp_path / "fw"
    expected = _stage_binaries(fw_dir, ["ex3-waveshare-nano", "custom-dev"])
    out_file = tmp_path / "manifest.json"

    monkeypatch.chdir(tmp_path)
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "generate_manifest.py",
            "--channel", "beta",
            "--version", "v1.2.0-beta.1",
            "--firmware-dir", str(fw_dir),
            "--base-url", "https://github.com/acme/repo/releases/download/v1.2.0-beta.1",
            "--manifest-url", "https://raw.githubusercontent.com/acme/repo/main/manifest.json",
            "--output", str(out_file),
        ],
    )

    gm.main()

    manifest = json.loads(out_file.read_text(encoding="utf-8"))
    assert manifest["manifestVersion"] == 1
    beta = manifest["channels"]["beta"]
    assert beta["version"] == "v1.2.0-beta.1"
    assert beta["securityVersion"] == 3
    assert [a["board"] for a in beta["assets"]] == ["ex3-waveshare-nano", "custom-dev"]
    for asset in beta["assets"]:
        size, digest = expected[asset["board"]]
        assert asset["size"] == size
        assert asset["sha256"] == digest


def test_generate_manifest_cli_multi_channel_autodetects_boards_and_rejects_empty_boards(
    tmp_path, monkeypatch, capsys
):
    (tmp_path / "platformio.ini").write_text(
        "[platformio]\ndefault_envs = ex3-waveshare-nano\n",
        encoding="utf-8",
    )
    out_file = tmp_path / "manifest.json"

    monkeypatch.chdir(tmp_path)
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "generate_manifest.py",
            "--channels", "stable,dev",
            "--versions", "v1.0.0,v1.1.0-dev.1",
            "--security-versions", "2,2",
            "--base-urls", "https://example.com/v1.0.0,https://example.com/v1.1.0-dev.1",
            "--manifest-url", "https://example.com/manifest.json",
            "--output", str(out_file),
        ],
    )
    gm.main()
    manifest = json.loads(out_file.read_text(encoding="utf-8"))
    assert manifest["manifestVersion"] == 1
    assert manifest["channels"]["stable"]["assets"][0]["board"] == "ex3-waveshare-nano"
    assert manifest["channels"]["dev"]["assets"][0]["board"] == "ex3-waveshare-nano"

    # Explicit empty --boards must still fail closed in both modes
    for mode_args in (
        ["--channel", "stable", "--version", "v1.0.0", "--base-url", "https://example.com/v1.0.0", "--boards", ""],
        [
            "--channels", "stable",
            "--versions", "v1.0.0",
            "--security-versions", "1",
            "--base-urls", "https://example.com/v1.0.0",
            "--boards", "",
        ],
    ):
        monkeypatch.setattr(
            sys,
            "argv",
            ["generate_manifest.py", "--manifest-url", "https://example.com/manifest.json", *mode_args],
        )
        with pytest.raises(SystemExit) as exc_info:
            gm.main()
        assert exc_info.value.code == 1
        assert "ERROR: --boards must specify at least one board" in capsys.readouterr().err


# --- BOARD_ID parity and length pre-flight validation tests ---


def test_detect_board_id_from_platformio_handles_interpolation_extends_overrides_and_cycles(
    tmp_path,
):
    ini = tmp_path / "platformio.ini"
    ini.write_text(
        "[env:base]\n"
        "build_flags = -DBOARD_ID=\\\"base-board\\\"\n"
        "[common]\n"
        "build_flags = -DFOO=1\n"
        "[env:direct]\n"
        "build_flags = -DBOARD_ID=\\\"esp32s3nano\\\"\n"
        "[env:interp]\n"
        "build_flags =\n"
        "    ${common.build_flags}\n"
        "    -DBOARD_ID=\\\"interp-board\\\"\n"
        "[env:inherited]\n"
        "extends = env:base\n"
        "[env:overridden]\n"
        "build_flags =\n"
        "    ${env:base.build_flags}\n"
        "    -DBOARD_ID=\\\"final-board\\\"\n"
        "[env:cyclic_a]\n"
        "build_flags = ${env:cyclic_b.build_flags} -DBOARD_ID=unquoted_id\n"
        "[env:cyclic_b]\n"
        "build_flags = ${env:cyclic_a.build_flags}\n",
        encoding="utf-8",
    )

    assert gm.detect_board_id_from_platformio("direct", str(ini)) == "esp32s3nano"
    assert gm.detect_board_id_from_platformio("interp", str(ini)) == "interp-board"
    assert gm.detect_board_id_from_platformio("inherited", str(ini)) == "base-board"
    assert gm.detect_board_id_from_platformio("overridden", str(ini)) == "final-board"
    assert gm.detect_board_id_from_platformio("cyclic_a", str(ini)) == "unquoted_id"
    assert gm.detect_board_id_from_platformio("missing-env", str(ini)) is None
    assert gm.detect_board_id_from_platformio("direct", str(tmp_path / "absent.ini")) is None


def test_validate_board_ids_enforces_parity_and_max_length(tmp_path, capsys):
    ini = tmp_path / "platformio.ini"
    ini.write_text(
        "[env:good-board]\n"
        "build_flags = -DBOARD_ID=\\\"good-board\\\"\n"
        "[env:mismatched-env]\n"
        "build_flags = -DBOARD_ID=\\\"other-board\\\"\n",
        encoding="utf-8",
    )

    # Matching board passes
    dr.validate_board_ids(["good-board"], dry_run=False, platformio_ini_path=str(ini))

    # Missing platformio.ini passes cleanly
    dr.validate_board_ids(
        ["good-board"], dry_run=False, platformio_ini_path=str(tmp_path / "missing.ini")
    )

    # Mismatched board aborts in live mode
    with pytest.raises(SystemExit) as exc_info:
        dr.validate_board_ids(["mismatched-env"], dry_run=False, platformio_ini_path=str(ini))
    assert exc_info.value.code == 1
    assert 'compiles with -DBOARD_ID="other-board"' in capsys.readouterr().err

    # Mismatched board warns without exiting in dry-run mode
    dr.validate_board_ids(["mismatched-env"], dry_run=True, platformio_ini_path=str(ini))
    assert "would abort in live mode" in capsys.readouterr().out

    # Over-length board ID (> 23 chars) aborts in live mode and warns in dry-run mode
    long_board = "a" * 24
    with pytest.raises(SystemExit) as exc_info:
        dr.validate_board_ids([long_board], dry_run=False, platformio_ini_path=str(ini))
    assert exc_info.value.code == 1
    assert "max 23" in capsys.readouterr().err

    dr.validate_board_ids([long_board], dry_run=True, platformio_ini_path=str(ini))
    assert "would abort in live mode" in capsys.readouterr().out


def test_repo_platformio_board_ids_match_env_names():
    repo_root = Path(__file__).resolve().parents[2]
    repo_ini = str(repo_root / "platformio.ini")
    for env_name in ("esp32dev", "esp32dev_ota", "esp32s3nano", "esp32s3nano_ble_ota", "crowpanel-128-rotary"):
        assert gm.detect_board_id_from_platformio(env_name, repo_ini) == env_name


# --- --passphrase-env validation and OpenSSL forwarding tests ---


def test_validate_passphrase_env(monkeypatch, capsys):
    dr.validate_passphrase_env(None, dry_run=False)

    monkeypatch.delenv("OTA_SIGN_PASS", raising=False)
    with pytest.raises(SystemExit) as exc_info:
        dr.validate_passphrase_env("OTA_SIGN_PASS", dry_run=False)
    assert exc_info.value.code == 1
    assert "not set or empty" in capsys.readouterr().err

    dr.validate_passphrase_env("OTA_SIGN_PASS", dry_run=True)
    assert "would abort in live mode" in capsys.readouterr().out

    with pytest.raises(SystemExit) as exc_info:
        dr.validate_passphrase_env("BAD;VAR", dry_run=False)
    assert exc_info.value.code == 1
    assert "Invalid --passphrase-env" in capsys.readouterr().err

    monkeypatch.setenv("OTA_SIGN_PASS", "bench-secret-value")
    dr.validate_passphrase_env("OTA_SIGN_PASS", dry_run=False)


def test_sign_firmware_forwards_passphrase_env_without_leaking_secret(tmp_path, monkeypatch):
    artifacts_dir = tmp_path / "release"
    artifacts_dir.mkdir()
    (artifacts_dir / "firmware-esp32s3nano_ble_ota.bin").write_bytes(b"firmware")

    monkeypatch.setenv("OTA_SIGN_PASS", "super-secret-passphrase")
    monkeypatch.setattr(dr, "ARTIFACTS_DIR", str(artifacts_dir))

    recorded = []

    def fake_run(cmd, *args, **kwargs):
        recorded.append(cmd)
        return subprocess.CompletedProcess(cmd, 0, stdout="", stderr="")

    monkeypatch.setattr(dr.subprocess, "run", fake_run)

    dr.sign_firmware(
        private_key=str(tmp_path / "priv.pem"),
        dry_run=False,
        boards=["esp32s3nano_ble_ota"],
        passphrase_env="OTA_SIGN_PASS",
    )

    assert len(recorded) == 1
    cmd = recorded[0]
    assert "-passin" in cmd
    assert cmd[cmd.index("-passin") + 1] == "env:OTA_SIGN_PASS"
    assert "super-secret-passphrase" not in " ".join(cmd)


def test_update_manifest_forwards_passphrase_env_when_signing(tmp_path, monkeypatch):
    artifacts_dir = tmp_path / "release"
    releases_dir = tmp_path / "releases"
    releases_dir.mkdir()
    boards = ["esp32s3nano_ble_ota"]
    _stage_binaries(artifacts_dir, boards)
    monkeypatch.setenv("OTA_SIGN_PASS", "super-secret-passphrase")

    recorded = []

    def fake_run(cmd, *args, **kwargs):
        recorded.append(cmd)
        if cmd[0] == "openssl":
            out_idx = cmd.index("-out") + 1
            with open(cmd[out_idx], "wb") as f:
                f.write(b"fake-sig")
        return subprocess.CompletedProcess(cmd, 0, stdout="deadbeef123456\n", stderr="")

    monkeypatch.setattr(dr.subprocess, "run", fake_run)

    dr.update_manifest(
        tag="v1.0.1-dev.1",
        repo_slug=RELEASES_SLUG,
        private_key=str(tmp_path / "priv.pem"),
        releases_dir=str(releases_dir),
        dry_run=False,
        boards=boards,
        security_version=1,
        artifacts_dir=str(artifacts_dir),
        passphrase_env="OTA_SIGN_PASS",
    )

    openssl_cmds = [c for c in recorded if c and c[0] == "openssl"]
    assert len(openssl_cmds) == 1
    cmd = openssl_cmds[0]
    assert "-passin" in cmd
    assert cmd[cmd.index("-passin") + 1] == "env:OTA_SIGN_PASS"
    assert "super-secret-passphrase" not in " ".join(cmd)


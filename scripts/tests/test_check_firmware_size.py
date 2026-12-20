"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/tests/test_check_firmware_size.py
Description: pytest suite for scripts/check_firmware_size.py.

    Run: python3.13 -m pytest scripts/tests/test_check_firmware_size.py -v
"""

from __future__ import annotations

import os
import sys
from pathlib import Path

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REPO_ROOT = Path(SCRIPTS).parent
sys.path.insert(0, SCRIPTS)

import check_firmware_size as cfs  # noqa: E402


def _write_file(path: Path, size_bytes: int) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"\x00" * size_bytes)
    return path


def _write_partitions(path: Path, content: str) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


# --- parse_partition_size ---


@pytest.mark.parametrize(
    ("raw", "expected"),
    [
        ("0x180000", 1572864),
        ("0X10000", 65536),
        ("1572864", 1572864),
        ("4096", 4096),
        ("128K", 128 * 1024),
        ("128k", 128 * 1024),
        ("2M", 2 * 1024 * 1024),
        ("2m", 2 * 1024 * 1024),
        ("  0x180000  # 1.5 MiB app slot", 1572864),
        ("512k # comment", 512 * 1024),
    ],
)
def test_parse_partition_size_valid(raw: str, expected: int) -> None:
    assert cfs.parse_partition_size(raw) == expected


@pytest.mark.parametrize(
    "raw",
    [
        "",
        "   ",
        "# only a comment",
        "0",
        "0x0",
        "0K",
        "0M",
        "-1024",
        "-0x1000",
        "+1024",
        "1.5M",
        "1024G",
        "0x",
        "0x10K",
        "0X2m",
        "K",
        "10 24",
        "abc",
    ],
)
def test_parse_partition_size_invalid(raw: str) -> None:
    with pytest.raises(ValueError):
        cfs.parse_partition_size(raw)


# --- find_app_slot ---


def test_find_app_slot_prefers_ota0_over_factory_and_app0(tmp_path: Path) -> None:
    csv_file = _write_partitions(
        tmp_path / "partitions.csv",
        """
        # Name, Type, SubType, Offset, Size, Flags

        nvs,      data, nvs,     0x9000,   0x5000,
        factory,  app,  factory, 0x10000,  0x100000,
        app0,     app,  ota_1,   0x110000, 0x120000,
        ota_slot, app,  ota_0,   0x230000, 0x180000,  # preferred
        """,
    )
    assert cfs.find_app_slot(csv_file) == ("ota_slot", "ota_0", 0x180000)


def test_find_app_slot_falls_back_to_app0(tmp_path: Path) -> None:
    csv_file = _write_partitions(
        tmp_path / "partitions.csv",
        """
        # Header comment
        factory, app, factory, 0x10000,  0x100000,
        app0,    app, ota_1,   0x110000, 0x140000,
        """,
    )
    assert cfs.find_app_slot(csv_file) == ("app0", "ota_1", 0x140000)


def test_find_app_slot_falls_back_to_factory(tmp_path: Path) -> None:
    csv_file = _write_partitions(
        tmp_path / "partitions.csv",
        """
        nvs,     data, nvs,     0x9000,  0x5000,
        factory, app,  factory, 0x10000, 1M,
        """,
    )
    assert cfs.find_app_slot(csv_file) == ("factory", "factory", 1024 * 1024)


def test_find_app_slot_raises_when_missing_app_partition(tmp_path: Path) -> None:
    csv_file = _write_partitions(
        tmp_path / "partitions.csv",
        """
        nvs,     data, nvs,    0x9000,  0x5000,
        storage, data, spiffs, 0x10000, 0x20000,
        """,
    )
    with pytest.raises(ValueError, match=str(csv_file.name)):
        cfs.find_app_slot(csv_file)


def test_find_app_slot_real_esp32dev_partitions() -> None:
    real_csv = REPO_ROOT / "hardware" / "esp32dev" / "partitions.csv"
    assert cfs.find_app_slot(real_csv) == ("app0", "ota_0", 1572864)


# --- evaluate_size & CLI threshold behavior ---


@pytest.mark.parametrize(
    ("fw_bytes", "slot_bytes", "expected_status", "expected_exit", "expected_fragment"),
    [
        (1200000, 1572864, "OK", 0, "76.3% used, 364.1 KB free"),
        (850000, 1000000, "OK", 0, "85.0% used, 146.5 KB free"),
        (1456128, 1572864, "WARNING", 0, "92.6% used, 114.0 KB free"),
        (980000, 1000000, "WARNING", 0, "98.0% used, 19.5 KB free"),
        (1560000, 1572864, "FAIL", 1, "99.2% used, 12.6 KB free"),
        (1600000, 1572864, "FAIL", 1, "101.7% used, -26.5 KB free"),
    ],
)
def test_threshold_boundaries_cli(
    tmp_path: Path,
    capsys: pytest.CaptureFixture[str],
    fw_bytes: int,
    slot_bytes: int,
    expected_status: str,
    expected_exit: int,
    expected_fragment: str,
) -> None:
    fw_path = _write_file(tmp_path / "firmware.bin", fw_bytes)
    part_path = _write_partitions(
        tmp_path / "partitions.csv",
        f"app0, app, ota_0, 0x10000, {slot_bytes},\n",
    )

    rc = cfs.main(
        [
            "--firmware",
            str(fw_path),
            "--partitions",
            str(part_path),
            "--env",
            "esp32dev_ota",
        ]
    )
    captured = capsys.readouterr()

    assert rc == expected_exit
    if expected_status == "FAIL":
        assert f"[{expected_status}] esp32dev_ota: {fw_bytes} / {slot_bytes} bytes" in captured.err
        assert expected_fragment in captured.err
        assert "fail > 98.0%" in captured.err
        assert captured.out == ""
    else:
        assert f"[{expected_status}] esp32dev_ota: {fw_bytes} / {slot_bytes} bytes" in captured.out
        assert expected_fragment in captured.out
        assert captured.err == ""
        if expected_status == "WARNING":
            assert "warn > 85.0%" in captured.out
        else:
            assert "warn >" not in captured.out


def test_github_annotations(tmp_path: Path, capsys: pytest.CaptureFixture[str]) -> None:
    part_path = _write_partitions(
        tmp_path / "partitions.csv",
        "app0, app, ota_0, 0x10000, 1572864,\n",
    )

    # OK -> no annotation
    ok_fw = _write_file(tmp_path / "ok.bin", 1200000)
    assert (
        cfs.main(
            ["--firmware", str(ok_fw), "--partitions", str(part_path), "--github-annotations"]
        )
        == 0
    )
    out, err = capsys.readouterr()
    assert "::warning::" not in out
    assert "::error::" not in out
    assert err == ""

    # WARNING -> ::warning:: on stdout
    warn_fw = _write_file(tmp_path / "warn.bin", 1456128)
    assert (
        cfs.main(
            ["--firmware", str(warn_fw), "--partitions", str(part_path), "--github-annotations"]
        )
        == 0
    )
    out, err = capsys.readouterr()
    assert "::warning::[WARNING]" in out
    assert err == ""

    # FAIL -> ::error:: on stdout and summary on stderr
    fail_fw = _write_file(tmp_path / "fail.bin", 1560000)
    assert (
        cfs.main(
            ["--firmware", str(fail_fw), "--partitions", str(part_path), "--github-annotations"]
        )
        == 1
    )
    out, err = capsys.readouterr()
    assert "::error::[FAIL]" in out
    assert "[FAIL]" in err


# --- Validation / error exit code 2 ---


@pytest.mark.parametrize(
    ("warn_pct", "fail_pct"),
    [
        (90.0, 80.0),
        (-1.0, 98.0),
        (85.0, -5.0),
        (85.0, 100.1),
        (float("nan"), 98.0),
        (85.0, float("inf")),
    ],
)
def test_invalid_thresholds_exit_2(
    tmp_path: Path,
    capsys: pytest.CaptureFixture[str],
    warn_pct: float,
    fail_pct: float,
) -> None:
    fw_path = _write_file(tmp_path / "firmware.bin", 1000)
    part_path = _write_partitions(tmp_path / "partitions.csv", "app0, app, ota_0, 0x10000, 2000,\n")
    rc = cfs.main(
        [
            "--firmware",
            str(fw_path),
            "--partitions",
            str(part_path),
            "--warn-pct",
            str(warn_pct),
            "--fail-pct",
            str(fail_pct),
        ]
    )
    captured = capsys.readouterr()
    assert rc == 2
    assert "Error:" in captured.err


def test_missing_files_and_bad_arg_combinations_exit_2(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    fw_path = _write_file(tmp_path / "firmware.bin", 1000)
    part_path = _write_partitions(tmp_path / "partitions.csv", "app0, app, ota_0, 0x10000, 2000,\n")

    # No args
    assert cfs.main([]) == 2
    assert "Error:" in capsys.readouterr().err

    # --firmware without --partitions
    assert cfs.main(["--firmware", str(fw_path)]) == 2
    assert "Error:" in capsys.readouterr().err

    # --partitions without --firmware
    assert cfs.main(["--partitions", str(part_path)]) == 2
    assert "Error:" in capsys.readouterr().err

    # --project-dir without --env
    assert cfs.main(["--project-dir", str(tmp_path)]) == 2
    assert "Error:" in capsys.readouterr().err

    # Missing firmware file
    assert cfs.main(["--firmware", str(tmp_path / "nope.bin"), "--partitions", str(part_path)]) == 2
    assert "Error:" in capsys.readouterr().err

    # Missing partitions file
    assert cfs.main(["--firmware", str(fw_path), "--partitions", str(tmp_path / "nope.csv")]) == 2
    assert "Error:" in capsys.readouterr().err


# --- resolve_env_paths & --project-dir / --env mode ---


def test_resolve_env_paths_multilevel_extends_and_relative_path(
    tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    proj_dir = tmp_path / "sample-app"
    proj_dir.mkdir()
    part_file = _write_partitions(
        tmp_path / "hardware" / "esp32dev" / "partitions.csv",
        "app0, app, ota_0, 0x10000, 0x180000,\n",
    )
    fw_file = _write_file(proj_dir / ".pio" / "build" / "esp32dev_ota" / "firmware.bin", 1456128)
    (proj_dir / "platformio.ini").write_text(
        """
[env:common_base]
board_build.partitions = ../hardware/esp32dev/partitions.csv

[env:esp32dev]
extends = env:common_base

[env:esp32dev_ota]
extends = env:esp32dev
""",
        encoding="utf-8",
    )

    resolved_fw, resolved_part = cfs.resolve_env_paths(proj_dir, "esp32dev_ota")
    assert resolved_fw == fw_file
    assert resolved_part == part_file.resolve()

    rc = cfs.main(["--project-dir", str(proj_dir), "--env", "esp32dev_ota"])
    captured = capsys.readouterr()
    assert rc == 0
    assert "[WARNING] esp32dev_ota: 1456128 / 1572864 bytes (92.6% used, 114.0 KB free)" in captured.out


def test_resolve_env_paths_cycle_safety_and_missing_option(tmp_path: Path) -> None:
    (tmp_path / "platformio.ini").write_text(
        """
[env:alpha]
extends = env:beta

[env:beta]
extends = env:alpha, env:gamma

[env:gamma]
framework = arduino
""",
        encoding="utf-8",
    )
    with pytest.raises(ValueError, match="board_build.partitions"):
        cfs.resolve_env_paths(tmp_path, "alpha")


def test_resolve_env_paths_missing_ini_and_section(tmp_path: Path) -> None:
    with pytest.raises(ValueError, match="platformio.ini"):
        cfs.resolve_env_paths(tmp_path, "esp32dev")

    (tmp_path / "platformio.ini").write_text("[env:other]\n", encoding="utf-8")
    with pytest.raises(ValueError, match="env:esp32dev"):
        cfs.resolve_env_paths(tmp_path, "esp32dev")


def test_find_app_slot_and_resolve_env_paths_utf8_bom(tmp_path: Path) -> None:
    csv_file = tmp_path / "partitions.csv"
    csv_file.write_text("app0, app, ota_0, 0x10000, 0x180000,\n", encoding="utf-8-sig")
    assert cfs.find_app_slot(csv_file) == ("app0", "ota_0", 0x180000)

    (tmp_path / "platformio.ini").write_text(
        "[env:esp32dev]\nboard_build.partitions = partitions.csv\n",
        encoding="utf-8-sig",
    )
    _, resolved_part = cfs.resolve_env_paths(tmp_path, "esp32dev")
    assert resolved_part == csv_file.resolve()


def test_resolve_env_paths_interpolation_valid(tmp_path: Path) -> None:
    part_file = _write_partitions(
        tmp_path / "hardware" / "esp32dev" / "partitions.csv",
        "app0, app, ota_0, 0x10000, 0x180000,\n",
    )
    (tmp_path / "platformio.ini").write_text(
        """
[common]
hw_dir = hardware

[env:esp32dev]
board_dir = esp32dev
part_file = partitions.csv
board_build.partitions = ${common.hw_dir}/${env.board_dir}/${env.part_file}

[env:esp32dev_ota]
extends = env:esp32dev
board_build.partitions = ${env:esp32dev.board_build.partitions}
""",
        encoding="utf-8",
    )
    _, resolved_part = cfs.resolve_env_paths(tmp_path, "esp32dev_ota")
    assert resolved_part == part_file.resolve()

    # Also support bare env name reference (${esp32dev.board_build.partitions})
    (tmp_path / "platformio.ini").write_text(
        """
[env:esp32dev]
board_build.partitions = hardware/esp32dev/partitions.csv

[env:esp32dev_ota]
board_build.partitions = ${esp32dev.board_build.partitions}
""",
        encoding="utf-8",
    )
    _, resolved_part2 = cfs.resolve_env_paths(tmp_path, "esp32dev_ota")
    assert resolved_part2 == part_file.resolve()


def test_resolve_env_paths_interpolation_missing_target(tmp_path: Path) -> None:
    (tmp_path / "platformio.ini").write_text(
        """
[env:esp32dev]
board_build.partitions = ${common.missing_dir}/partitions.csv
""",
        encoding="utf-8",
    )
    with pytest.raises(ValueError, match="Unresolved interpolation"):
        cfs.resolve_env_paths(tmp_path, "esp32dev")


def test_resolve_env_paths_interpolation_cycle(tmp_path: Path) -> None:
    (tmp_path / "platformio.ini").write_text(
        """
[env:esp32dev]
a = ${env.b}
b = ${env.a}
board_build.partitions = ${env.a}
""",
        encoding="utf-8",
    )
    with pytest.raises(ValueError, match="Cyclic interpolation"):
        cfs.resolve_env_paths(tmp_path, "esp32dev")

    (tmp_path / "platformio.ini").write_text(
        """
[env:esp32dev]
board_build.partitions = ${env.board_build.partitions}
""",
        encoding="utf-8",
    )
    with pytest.raises(ValueError, match="Cyclic interpolation"):
        cfs.resolve_env_paths(tmp_path, "esp32dev")

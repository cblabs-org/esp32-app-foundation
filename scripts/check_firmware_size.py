#!/usr/bin/env python3
"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/check_firmware_size.py
Description: Check firmware.bin size against the app slot (ota_0 / app0 / factory)
             declared in a PlatformIO partitions.csv table.

             Usage:
                 python3 scripts/check_firmware_size.py \\
                     --firmware .pio/build/esp32dev_ota/firmware.bin \\
                     --partitions hardware/esp32dev/partitions.csv \\
                     --env esp32dev_ota

                 python3 scripts/check_firmware_size.py \\
                     --project-dir . --env esp32dev_ota --github-annotations
"""

from __future__ import annotations

import argparse
import configparser
import csv
import math
import re
import sys
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

_SIZE_RE = re.compile(r"^(?:0[xX][0-9a-fA-F]+|[0-9]+[kKmM]?)$")
_INTERP_RE = re.compile(r"\$\{([^{}]+)\}")
_MAX_INTERP_DEPTH = 16
_MULTIPLIERS: dict[str, int] = {
    "": 1,
    "k": 1024,
    "K": 1024,
    "m": 1024 * 1024,
    "M": 1024 * 1024,
}
_EXTENDS_SPLIT_RE = re.compile(r"[\s,]+")


@dataclass(frozen=True)
class SizeReport:
    """Result of comparing a firmware binary size against an app partition slot."""

    firmware_bytes: int
    slot_bytes: int
    pct_used: float
    free_bytes: int
    free_kb: float
    status: str
    exit_code: int


def parse_partition_size(raw: str) -> int:
    """Parse an Espressif partition size value into a positive integer byte count.

    Supports decimal (with optional K/k/M/m binary suffixes) and hexadecimal
    (0x/0X, no suffix). Inline '#' comments and surrounding whitespace are
    stripped before parsing.
    """
    cleaned = raw.split("#", 1)[0].strip()
    if not cleaned:
        raise ValueError("Partition size is empty")

    if not _SIZE_RE.match(cleaned):
        raise ValueError(f"Invalid partition size value: {raw!r}")

    if cleaned.startswith(("0x", "0X")):
        size_bytes = int(cleaned, 16)
    elif cleaned[-1] in _MULTIPLIERS:
        size_bytes = int(cleaned[:-1], 10) * _MULTIPLIERS[cleaned[-1]]
    else:
        size_bytes = int(cleaned, 10)

    if size_bytes <= 0:
        raise ValueError(f"Partition size must be positive, got {size_bytes} from {raw!r}")
    return size_bytes


def find_app_slot(partitions_csv: Path) -> tuple[str, str, int]:
    """Locate the primary app partition slot in a PlatformIO partitions.csv file.

    Selection priority:
      1. First row with type == "app" and subtype == "ota_0".
      2. First row with name == "app0" and type == "app".
      3. First row with type == "app" and subtype == "factory".

    Returns:
        Tuple of (name, subtype, size_bytes).
    """
    csv_path = Path(partitions_csv)
    content = csv_path.read_text(encoding="utf-8-sig")

    ota0_match: tuple[str, str, int] | None = None
    app0_match: tuple[str, str, int] | None = None
    factory_match: tuple[str, str, int] | None = None

    for line_no, raw_line in enumerate(content.splitlines(), start=1):
        stripped = raw_line.split("#", 1)[0].strip()
        if not stripped:
            continue

        fields = [field.strip() for field in next(csv.reader([stripped]))]
        if len(fields) < 5:
            raise ValueError(
                f"Malformed partition row in {csv_path}:{line_no}: expected at least 5 fields, got {len(fields)}"
            )

        name, part_type, subtype, _offset, raw_size = fields[:5]
        part_type_lower = part_type.lower()
        subtype_lower = subtype.lower()

        if part_type_lower != "app":
            continue

        if subtype_lower == "ota_0" and ota0_match is None:
            ota0_match = (name, subtype, parse_partition_size(raw_size))
        elif name == "app0" and app0_match is None:
            app0_match = (name, subtype, parse_partition_size(raw_size))
        elif subtype_lower == "factory" and factory_match is None:
            factory_match = (name, subtype, parse_partition_size(raw_size))

    for candidate in (ota0_match, app0_match, factory_match):
        if candidate is not None:
            return candidate

    raise ValueError(f"No app partition slot (ota_0, app0, or factory) found in {csv_path}")


def resolve_env_paths(project_dir: Path, env: str) -> tuple[Path, Path]:
    """Resolve (firmware_path, partitions_path) for a PlatformIO environment.

    Walks [env:<env>] and any parent sections listed in `extends` (guarding
    against cycles) to find `board_build.partitions`.
    """
    proj_dir = Path(project_dir)
    ini_path = proj_dir / "platformio.ini"
    if not ini_path.is_file():
        raise ValueError(f"platformio.ini not found in {proj_dir}")

    parser = configparser.ConfigParser(interpolation=None, strict=False)
    try:
        read_files = parser.read(ini_path, encoding="utf-8-sig")
    except (configparser.Error, OSError) as exc:
        raise ValueError(f"Failed to parse {ini_path}: {exc}") from exc
    if not read_files:
        raise ValueError(f"Unable to read {ini_path}")

    start_section = f"env:{env}"
    if not parser.has_section(start_section):
        raise ValueError(f"Section [{start_section}] not found in {ini_path}")

    def _find_option_in_tree(root_section: str, option: str) -> tuple[str, str] | None:
        stack: list[str] = [root_section]
        visited: set[str] = set()
        while stack:
            section = stack.pop()
            if section in visited or not parser.has_section(section):
                continue
            visited.add(section)

            if parser.has_option(section, option):
                return section, parser.get(section, option)

            if parser.has_option(section, "extends"):
                raw_extends = parser.get(section, "extends")
                parents = [token for token in _EXTENDS_SPLIT_RE.split(raw_extends.strip()) if token]
                # Push in reverse order so earlier parents are visited first (DFS).
                for parent in reversed(parents):
                    if parser.has_section(parent):
                        target = parent
                    elif not parent.startswith("env:") and parser.has_section(f"env:{parent}"):
                        target = f"env:{parent}"
                    else:
                        continue
                    if target not in visited:
                        stack.append(target)
        return None

    def _resolve_value(raw_value: str, depth: int, active: frozenset[tuple[str, str]]) -> str:
        if depth > _MAX_INTERP_DEPTH:
            raise ValueError(
                f"Interpolation depth exceeded (>{_MAX_INTERP_DEPTH}) while resolving {raw_value!r} in {ini_path}"
            )

        def _replace(match: re.Match[str]) -> str:
            expr = match.group(1).strip()
            section_ref, sep, option = expr.partition(".")
            if not sep or not section_ref or not option:
                raise ValueError(f"Invalid interpolation reference '${{{expr}}}' in {ini_path}")

            if section_ref == "env":
                target_section = start_section
            elif parser.has_section(section_ref):
                target_section = section_ref
            elif not section_ref.startswith("env:") and parser.has_section(f"env:{section_ref}"):
                target_section = f"env:{section_ref}"
            else:
                raise ValueError(f"Unresolved interpolation reference '${{{expr}}}' in {ini_path}")

            found = _find_option_in_tree(target_section, option)
            if found is None:
                raise ValueError(f"Unresolved interpolation reference '${{{expr}}}' in {ini_path}")

            found_section, ref_raw = found
            key = (found_section, option.lower())
            if key in active:
                raise ValueError(f"Cyclic interpolation detected for '${{{expr}}}' in {ini_path}")

            return _resolve_value(ref_raw.strip(), depth + 1, active | {key})

        return _INTERP_RE.sub(_replace, raw_value)

    found_partitions = _find_option_in_tree(start_section, "board_build.partitions")
    raw_partitions: str | None = None
    if found_partitions is not None:
        part_section, part_value = found_partitions
        expanded = _resolve_value(
            part_value.strip(),
            0,
            frozenset({(part_section, "board_build.partitions")}),
        )
        candidate = expanded.strip().strip('"').strip("'")
        if candidate:
            raw_partitions = candidate

    if raw_partitions is None:
        raise ValueError(
            f"Option 'board_build.partitions' not found for [{start_section}] (including extends) in {ini_path}"
        )

    partitions_path = Path(raw_partitions)
    if not partitions_path.is_absolute():
        partitions_path = (proj_dir / partitions_path).resolve()

    firmware_path = proj_dir / ".pio" / "build" / env / "firmware.bin"
    return firmware_path, partitions_path


def _validate_thresholds(warn_pct: float, fail_pct: float) -> None:
    """Validate warning and failure percentage thresholds."""
    if not math.isfinite(warn_pct) or not math.isfinite(fail_pct):
        raise ValueError("Thresholds must be finite numbers")
    if warn_pct < 0.0 or fail_pct < 0.0:
        raise ValueError("Thresholds must be non-negative")
    if warn_pct > fail_pct:
        raise ValueError(f"warn_pct ({warn_pct}) must not exceed fail_pct ({fail_pct})")
    if fail_pct > 100.0:
        raise ValueError(f"fail_pct ({fail_pct}) must not exceed 100.0")


def evaluate_size(
    firmware_bytes: int,
    slot_bytes: int,
    warn_pct: float = 85.0,
    fail_pct: float = 98.0,
) -> SizeReport:
    """Evaluate firmware binary usage against slot capacity and thresholds."""
    _validate_thresholds(warn_pct, fail_pct)
    if firmware_bytes < 0:
        raise ValueError(f"firmware_bytes must be non-negative, got {firmware_bytes}")
    if slot_bytes <= 0:
        raise ValueError(f"slot_bytes must be positive, got {slot_bytes}")

    pct_used = (firmware_bytes / slot_bytes) * 100.0
    free_bytes = slot_bytes - firmware_bytes
    free_kb = free_bytes / 1024.0

    if pct_used > fail_pct:
        status = "FAIL"
        exit_code = 1
    elif pct_used > warn_pct:
        status = "WARNING"
        exit_code = 0
    else:
        status = "OK"
        exit_code = 0

    return SizeReport(
        firmware_bytes=firmware_bytes,
        slot_bytes=slot_bytes,
        pct_used=pct_used,
        free_bytes=free_bytes,
        free_kb=free_kb,
        status=status,
        exit_code=exit_code,
    )


def _format_summary(
    label: str,
    slot_name: str,
    slot_subtype: str,
    report: SizeReport,
    warn_pct: float,
    fail_pct: float,
) -> str:
    """Format the single-line human-readable firmware size summary."""
    if report.status == "FAIL":
        slot_detail = f"slot {slot_name}/{slot_subtype}, fail > {fail_pct:.1f}%"
    elif report.status == "WARNING":
        slot_detail = f"slot {slot_name}/{slot_subtype}, warn > {warn_pct:.1f}%"
    else:
        slot_detail = f"slot {slot_name}/{slot_subtype}"

    return (
        f"[{report.status}] {label}: {report.firmware_bytes} / {report.slot_bytes} bytes "
        f"({report.pct_used:.1f}% used, {report.free_kb:.1f} KB free) [{slot_detail}]"
    )


def build_parser() -> argparse.ArgumentParser:
    """Build the CLI argument parser."""
    parser = argparse.ArgumentParser(
        description="Check ESP32 firmware.bin size against its app partition slot."
    )
    parser.add_argument(
        "--firmware",
        help="Path to firmware.bin (required unless --project-dir and --env are provided).",
    )
    parser.add_argument(
        "--partitions",
        help="Path to partitions.csv (required unless --project-dir and --env are provided).",
    )
    parser.add_argument(
        "--project-dir",
        help="PlatformIO project directory (used with --env to auto-resolve paths).",
    )
    parser.add_argument(
        "--env",
        help="PlatformIO environment name (optional label in explicit mode; required with --project-dir).",
    )
    parser.add_argument(
        "--warn-pct",
        type=float,
        default=85.0,
        help="Warning threshold percentage (default: 85.0).",
    )
    parser.add_argument(
        "--fail-pct",
        type=float,
        default=98.0,
        help="Failure threshold percentage (default: 98.0).",
    )
    parser.add_argument(
        "--github-annotations",
        action="store_true",
        help="Emit GitHub Actions ::warning:: or ::error:: workflow annotations on stdout.",
    )
    return parser


def main(argv: Sequence[str] | None = None) -> int:
    """CLI entry point returning 0 (OK/WARNING), 1 (FAIL), or 2 (usage/input error)."""
    parser = build_parser()
    args = parser.parse_args(argv)

    try:
        _validate_thresholds(args.warn_pct, args.fail_pct)
    except ValueError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 2

    firmware_path: Path | None = Path(args.firmware) if args.firmware is not None else None
    partitions_path: Path | None = Path(args.partitions) if args.partitions is not None else None

    if args.project_dir is not None:
        if not args.env:
            print("Error: --env is required when --project-dir is specified.", file=sys.stderr)
            return 2
        if firmware_path is None or partitions_path is None:
            try:
                resolved_fw, resolved_part = resolve_env_paths(Path(args.project_dir), args.env)
            except ValueError as exc:
                print(f"Error: {exc}", file=sys.stderr)
                return 2
            if firmware_path is None:
                firmware_path = resolved_fw
            if partitions_path is None:
                partitions_path = resolved_part
    elif firmware_path is None or partitions_path is None:
        print(
            "Error: provide both --firmware and --partitions, or provide --project-dir and --env.",
            file=sys.stderr,
        )
        return 2

    if not firmware_path.is_file():
        print(f"Error: firmware file not found: {firmware_path}", file=sys.stderr)
        return 2
    if not partitions_path.is_file():
        print(f"Error: partitions file not found: {partitions_path}", file=sys.stderr)
        return 2

    try:
        slot_name, slot_subtype, slot_bytes = find_app_slot(partitions_path)
        firmware_bytes = firmware_path.stat().st_size
        report = evaluate_size(firmware_bytes, slot_bytes, args.warn_pct, args.fail_pct)
    except (OSError, ValueError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 2

    label = args.env if args.env else firmware_path.name
    summary = _format_summary(label, slot_name, slot_subtype, report, args.warn_pct, args.fail_pct)

    if report.status == "FAIL":
        print(summary, file=sys.stderr)
        if args.github_annotations:
            print(f"::error::{summary}")
    else:
        print(summary)
        if report.status == "WARNING" and args.github_annotations:
            print(f"::warning::{summary}")

    return report.exit_code


if __name__ == "__main__":
    sys.exit(main())

"""
ESP32 App Foundation (c) 2026 CB Labs

Module: scripts/semver_tags.py
Description: Single Python source of truth for parsing, validating, and ordering
    the repository's SemVer git tags.

    Channel precedence and numeric component bounds are loaded from the
    canonical cross-language contract at include/types/semver_spec.json,
    matching include/types/SemVer.hpp (verified by test_semver_parity.py).
    Plain `git tag --sort=-version:refname` gets channel precedence wrong
    (it ranks `dev` above `beta` alphabetically), so anything that needs
    "the highest tag" must sort with Version.key (or Version ordering ops).

Exported Constants/Classes/Functions:
- CHANNELS:             Ordered tuple of channel names (ascending precedence)
- RANK:                 Dict mapping channel name -> numeric rank (0..3)
- MAX_COMPONENT:        Maximum allowed uint32_t component value (4294967295)
- SEMVER_RE:            Compiled strict SemVer regex built from CHANNELS
- Version:              Validated immutable parsed SemVer tag
  - key:                Sort key honouring channel precedence
  - core:               (major, minor, patch) tuple
  - tag:                Canonical tag string with leading 'v' (e.g. "v1.0.0-beta.2")
  - without_v:          Canonical version string without leading 'v' (for BUILD_VERSION)
  - channel_rank:       Numeric precedence rank for this version's channel
- parse_channel_strict(): Validates channel name, raising ValueError if unknown
- channel_rank():       Returns numeric rank for channel name, raising ValueError if unknown
- is_semver_candidate(): True if string has a SemVer numeric core prefix (vX.Y.Z...)
- parse_tag_strict():   Strictly parses one tag string, raising ValueError on any error
- parse_tag():          Parses one tag string; returns None for non-SemVer tags, raises ValueError on overflow
- list_versions():      Reads and parses every SemVer tag in a repository
"""

from __future__ import annotations

import json
import os
import re
import subprocess
from dataclasses import dataclass

_SPEC_PATH = os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "include", "types", "semver_spec.json")
)


def _load_spec(path: str = _SPEC_PATH) -> tuple[tuple[str, ...], int]:
    """Load canonical channel ordering and component bounds from semver_spec.json."""
    with open(path, "r", encoding="utf-8") as fh:
        data = json.load(fh)
    channels = data.get("channels")
    max_component = data.get("max_component")
    if (
        not isinstance(channels, list)
        or not channels
        or not all(isinstance(c, str) and c for c in channels)
        or "stable" not in channels
        or channels[-1] != "stable"
        or len(set(channels)) != len(channels)
    ):
        raise RuntimeError(f"Invalid 'channels' definition in {path}: {channels!r}")
    if not isinstance(max_component, int) or isinstance(max_component, bool) or max_component < 0:
        raise RuntimeError(f"Invalid 'max_component' definition in {path}: {max_component!r}")
    return tuple(channels), max_component


CHANNELS, MAX_COMPONENT = _load_spec()
RANK: dict[str, int] = {name: i for i, name in enumerate(CHANNELS)}
_PRERELEASE_CHANNELS = tuple(c for c in CHANNELS if c != "stable")

# Strict unsigned decimal integer without multi-digit leading zeros (matches C++ SemVer.hpp).
_UINT_PART = r"(?:0|[1-9]\d*)"
_PRERELEASE_ALT = "|".join(re.escape(ch) for ch in _PRERELEASE_CHANNELS)

# v1.2.3, v1.2.3-beta.4, and the legacy unnumbered form v1.2.3-beta (pre = 0).
SEMVER_RE = re.compile(
    rf"^[vV]?({_UINT_PART})\.({_UINT_PART})\.({_UINT_PART})"
    rf"(?:-({_PRERELEASE_ALT})(?:\.({_UINT_PART}))?)?$"
)

# Matches tags shaped like SemVer cores so build/deploy scripts can distinguish
# malformed/unknown-channel version tags (e.g. v1.0.0-alpha.1, v01.0.0) from
# unrelated housekeeping tags (e.g. ota-manifest, sls-archive).
_SEMVER_CANDIDATE_RE = re.compile(r"^[vV]?\d+\.\d+\.\d+(?:$|-|\.)")


def _validate_component(name: str, value: int) -> None:
    if isinstance(value, bool) or not isinstance(value, int):
        raise ValueError(f"SemVer component '{name}' must be an int, got {value!r}")
    if value < 0 or value > MAX_COMPONENT:
        raise ValueError(
            f"SemVer component '{name}' value {value} is out of range [0, {MAX_COMPONENT}]"
        )


def parse_channel_strict(name: str) -> str:
    """Validate and return a canonical channel name, or raise ValueError."""
    if not isinstance(name, str) or name not in RANK:
        raise ValueError(
            f"Unknown release channel {name!r}; expected one of {', '.join(CHANNELS)}"
        )
    return name


def channel_rank(name: str) -> int:
    """Return the numeric precedence rank for a valid channel name, or raise ValueError."""
    return RANK[parse_channel_strict(name)]


def is_semver_candidate(tag: str) -> bool:
    """Return True if tag starts with a SemVer numeric core ([vV]X.Y.Z...)."""
    if not isinstance(tag, str):
        return False
    return _SEMVER_CANDIDATE_RE.match(tag.strip()) is not None


@dataclass(frozen=True)
class Version:
    """A validated parsed SemVer tag."""

    major: int
    minor: int
    patch: int
    channel: str = "stable"
    pre: int = 0

    def __post_init__(self) -> None:
        _validate_component("major", self.major)
        _validate_component("minor", self.minor)
        _validate_component("patch", self.patch)
        parse_channel_strict(self.channel)
        _validate_component("pre", self.pre)
        if self.channel == "stable" and self.pre != 0:
            raise ValueError(
                f"Stable version cannot have a non-zero pre-release number (got pre={self.pre})"
            )

    @property
    def channel_rank(self) -> int:
        """Numeric precedence rank for this version's channel."""
        return RANK[self.channel]

    @property
    def key(self) -> tuple[int, int, int, int, int]:
        """Sort key: core first, then channel precedence, then pre-release number."""
        return (self.major, self.minor, self.patch, RANK[self.channel], self.pre)

    @property
    def core(self) -> tuple[int, int, int]:
        """The (major, minor, patch) triple without channel."""
        return (self.major, self.minor, self.patch)

    @property
    def without_v(self) -> str:
        """Canonical version string without leading 'v' (e.g. '1.0.0-beta.2')."""
        base = f"{self.major}.{self.minor}.{self.patch}"
        return base if self.channel == "stable" else f"{base}-{self.channel}.{self.pre}"

    @property
    def tag(self) -> str:
        """Canonical tag name with leading 'v'; stable versions have no suffix."""
        return f"v{self.without_v}"

    def __lt__(self, other: object) -> bool:
        if not isinstance(other, Version):
            return NotImplemented
        return self.key < other.key

    def __le__(self, other: object) -> bool:
        if not isinstance(other, Version):
            return NotImplemented
        return self.key <= other.key

    def __gt__(self, other: object) -> bool:
        if not isinstance(other, Version):
            return NotImplemented
        return self.key > other.key

    def __ge__(self, other: object) -> bool:
        if not isinstance(other, Version):
            return NotImplemented
        return self.key >= other.key


def parse_tag_strict(tag: str) -> Version:
    """Strictly parse a SemVer tag string, raising ValueError on any error."""
    if not isinstance(tag, str):
        raise ValueError(f"Invalid SemVer tag: expected str, got {type(tag).__name__}")
    stripped = tag.strip()
    m = SEMVER_RE.match(stripped)
    if not m:
        raise ValueError(f"Invalid SemVer tag: {tag!r}")
    channel = m.group(4) or "stable"
    pre = int(m.group(5)) if m.group(5) is not None else 0
    return Version(int(m.group(1)), int(m.group(2)), int(m.group(3)), channel, pre)


def parse_tag(tag: str) -> Version | None:
    """Parse a tag string for repository scanning.

    Returns None for non-SemVer tags (e.g. 'ota-manifest', 'v0.0.2-test'),
    but raises ValueError if a matching SemVer tag overflows MAX_COMPONENT.
    """
    if not isinstance(tag, str):
        return None
    m = SEMVER_RE.match(tag.strip())
    if not m:
        return None
    channel = m.group(4) or "stable"
    pre = int(m.group(5)) if m.group(5) is not None else 0
    return Version(int(m.group(1)), int(m.group(2)), int(m.group(3)), channel, pre)


def list_versions(repo_dir: str = ".") -> list[Version]:
    """Return every SemVer tag in the repository at repo_dir (non-SemVer tags skipped)."""
    out = subprocess.run(
        ["git", "tag", "--list"], cwd=repo_dir, capture_output=True, text=True, check=True, timeout=10
    ).stdout
    versions = (parse_tag(t) for t in out.splitlines() if t.strip())
    return [v for v in versions if v is not None]

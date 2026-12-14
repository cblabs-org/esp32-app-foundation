"""
ESP32 App Foundation (c) 2026 CB Labs

https://github.com/cblabs-org/esp32-app-foundation

SPDX-License-Identifier: Apache-2.0

Module: scripts/tests/test_portal_builder.py
Description: pytest suite for scripts/portalBuilder.py covering consumer icon
             asset discovery, hyphenated header/symbol naming, markdown/dotfile
             filtering, deterministic gzip mtime=0 ETag generation, write-if-changed
             preservation, stale .hpp pruning, collision detection, and SCons
             CPPPATH registration.

    Run: python3 -m pytest scripts/tests/test_portal_builder.py
"""

import gzip
import os
import re
import sys
import time
import zlib

import pytest

SCRIPTS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, SCRIPTS)

import portalBuilder  # noqa: E402


class _FakeSConsEnv:
    def __init__(self, project_dir, fw_dir):
        self.project_dir = str(project_dir)
        self.fw_dir = str(fw_dir)
        self.cpppath = []

    def GetProjectOption(self, key):
        if key == "extra_scripts":
            return [f"pre:{os.path.join(self.fw_dir, 'scripts', 'portalBuilder.py')}"]
        return []

    def subst(self, expr):
        if expr == "$PROJECT_DIR":
            return self.project_dir
        return ""

    def AppendUnique(self, **kwargs):
        for path in kwargs.get("CPPPATH", []):
            if path not in self.cpppath:
                self.cpppath.append(path)


def _setup_fw_and_consumer(tmp_path):
    fw = tmp_path / "fw"
    (fw / "web" / "portal").mkdir(parents=True)
    (fw / "web" / "display").mkdir(parents=True)
    (fw / "modules" / "WifiManager" / "web").mkdir(parents=True)
    (fw / "scripts").mkdir(parents=True)

    (fw / "web" / "portal" / "index.html").write_text("<html></html>", encoding="utf-8")
    (fw / "modules" / "WifiManager" / "web" / "wifi.js").write_text("// wifi", encoding="utf-8")

    consumer = tmp_path / "consumer"
    (consumer / "web").mkdir(parents=True)
    return fw, consumer


def test_consumer_icons_and_hyphenated_symbols(tmp_path):
    fw, consumer = _setup_fw_and_consumer(tmp_path)
    (consumer / "web" / "favicon.svg").write_text("<svg/>", encoding="utf-8")
    (consumer / "web" / "favicon.ico").write_bytes(b"\x00\x00\x01\x00")
    (consumer / "web" / "icon-192.png").write_bytes(b"\x89PNG\r\n\x1a\n192")
    (consumer / "web" / "icon-512.png").write_bytes(b"\x89PNG\r\n\x1a\n512")
    (consumer / "web" / "brand-icon.svg").write_text("<svg>brand</svg>", encoding="utf-8")
    (consumer / "web" / "manifest.webmanifest").write_text('{"name":"App"}', encoding="utf-8")

    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))

    fw_out = fw / "include" / "portal_assets"
    c_out = consumer / "include" / "portal_assets"

    # Framework assets stay in fw_out
    assert (fw_out / "index_html.hpp").is_file()
    assert (fw_out / "wifi_js.hpp").is_file()
    assert not (c_out / "index_html.hpp").exists()

    # Consumer assets go to c_out with preserved hyphenated filenames & underscored symbols
    expected = [
        ("favicon_svg.hpp", "favicon_svg_gz"),
        ("favicon_ico.hpp", "favicon_ico_gz"),
        ("icon-192_png.hpp", "icon_192_png_gz"),
        ("icon-512_png.hpp", "icon_512_png_gz"),
        ("brand-icon_svg.hpp", "brand_icon_svg_gz"),
        ("manifest_webmanifest.hpp", "manifest_webmanifest_gz"),
    ]
    for hpp_name, sym in expected:
        hpp = c_out / hpp_name
        assert hpp.is_file(), f"missing {hpp_name}"
        text = hpp.read_text(encoding="utf-8")
        assert f"const size_t {sym}_len =" in text
        assert f"const char {sym}_etag[] =" in text
        assert f"const uint8_t {sym}[] PROGMEM =" in text
        assert f"#ifndef PORTAL_ASSETS_{sym.upper()}_HPP" in text


def test_skips_dotfiles_and_markdown_files(tmp_path):
    fw, consumer = _setup_fw_and_consumer(tmp_path)
    (consumer / "web" / ".DS_Store").write_bytes(b"junk")
    (consumer / "web" / "README.md").write_text("# Ignore me", encoding="utf-8")
    (consumer / "web" / "BRANDING.md").write_text("# Also ignore", encoding="utf-8")
    (consumer / "web" / "favicon.svg").write_text("<svg/>", encoding="utf-8")

    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))

    c_out = consumer / "include" / "portal_assets"
    assert sorted(p.name for p in c_out.iterdir()) == ["favicon_svg.hpp"]


def test_deterministic_etag_and_write_if_changed(tmp_path):
    fw, consumer = _setup_fw_and_consumer(tmp_path)
    svg_bytes = b'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"></svg>'
    (consumer / "web" / "favicon.svg").write_bytes(svg_bytes)

    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))

    hpp = consumer / "include" / "portal_assets" / "favicon_svg.hpp"
    first_content = hpp.read_text(encoding="utf-8")

    expected_gz = gzip.compress(svg_bytes, mtime=0)
    expected_crc = zlib.crc32(expected_gz) & 0xFFFFFFFF
    expected_etag = f'\\"{len(expected_gz):x}-{expected_crc:08x}\\"'
    assert f'const char favicon_svg_gz_etag[] = "{expected_etag}";' in first_content

    # Set an unmistakable past mtime and re-run without modifying sources
    old_mtime = time.time() - 120
    os.utime(hpp, (old_mtime, old_mtime))
    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))

    assert hpp.read_text(encoding="utf-8") == first_content
    assert abs(hpp.stat().st_mtime - old_mtime) < 1e-3

    # Changing source bytes updates header and ETag
    (consumer / "web" / "favicon.svg").write_bytes(svg_bytes + b" ")
    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    second_content = hpp.read_text(encoding="utf-8")
    assert second_content != first_content
    m1 = re.search(r'favicon_svg_gz_etag\[\] = "(.*?)";', first_content)
    m2 = re.search(r'favicon_svg_gz_etag\[\] = "(.*?)";', second_content)
    assert m1 and m2 and m1.group(1) != m2.group(1)


def test_prunes_stale_headers_on_deletion(tmp_path):
    fw, consumer = _setup_fw_and_consumer(tmp_path)
    (consumer / "web" / "favicon.svg").write_text("<svg/>", encoding="utf-8")
    (consumer / "web" / "brand-icon.svg").write_text("<svg>b</svg>", encoding="utf-8")

    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    c_out = consumer / "include" / "portal_assets"
    assert (c_out / "favicon_svg.hpp").is_file()
    assert (c_out / "brand-icon_svg.hpp").is_file()

    # Delete brand-icon.svg -> brand-icon_svg.hpp must be pruned
    (consumer / "web" / "brand-icon.svg").unlink()
    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    assert (c_out / "favicon_svg.hpp").is_file()
    assert not (c_out / "brand-icon_svg.hpp").exists()

    # Delete final consumer asset -> favicon_svg.hpp must also be pruned
    (consumer / "web" / "favicon.svg").unlink()
    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    assert not (c_out / "favicon_svg.hpp").exists()


def test_prunes_stale_headers_when_zero_assets_remain(tmp_path):
    fw = tmp_path / "fw"
    (fw / "web" / "portal").mkdir(parents=True)
    (fw / "web" / "portal" / "index.html").write_text("<html></html>", encoding="utf-8")
    consumer = tmp_path / "consumer"
    (consumer / "web").mkdir(parents=True)

    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    fw_out = fw / "include" / "portal_assets"
    assert (fw_out / "index_html.hpp").is_file()

    (fw / "web" / "portal" / "index.html").unlink()
    portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    assert not (fw_out / "index_html.hpp").exists()


def test_basename_collision_exits(tmp_path):
    fw, consumer = _setup_fw_and_consumer(tmp_path)
    (consumer / "web" / "index.html").write_text("<html>override</html>", encoding="utf-8")

    with pytest.raises(SystemExit) as exc:
        portalBuilder.build_web_portal(project_dir=str(consumer), fw_dir=str(fw))
    assert exc.value.code == 1


def test_scons_env_appends_consumer_include_cpppath(tmp_path):
    fw, consumer = _setup_fw_and_consumer(tmp_path)
    (consumer / "web" / "favicon.svg").write_text("<svg/>", encoding="utf-8")
    fake_env = _FakeSConsEnv(consumer, fw)

    portalBuilder.build_web_portal(scons_env=fake_env)

    expected_inc = os.path.join(str(consumer), "include")
    assert expected_inc in fake_env.cpppath
    assert (consumer / "include" / "portal_assets" / "favicon_svg.hpp").is_file()

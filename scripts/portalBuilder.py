_scons_env = None
try:
    Import("env")  # type: ignore[name-defined]
    _scons_env = env  # type: ignore[name-defined]
except NameError:
    pass

import os
import sys
import gzip
import zlib


def _prune_stale_headers(out_dir, expected_filenames):
    """Remove generated .hpp files in out_dir whose source assets were deleted."""
    if not os.path.isdir(out_dir):
        return
    for entry in sorted(os.listdir(out_dir)):
        if not entry.endswith(".hpp"):
            continue
        if entry not in expected_filenames:
            os.remove(os.path.join(out_dir, entry))


def build_web_portal(project_dir=None, fw_dir=None, scons_env=None):
    print("Building web portal assets...")

    # Resolve the framework root regardless of execution context.
    if fw_dir is not None:
        _FW = os.path.abspath(fw_dir)
    elif scons_env is not None:
        _scripts = scons_env.GetProjectOption("extra_scripts")
        _own = next((s for s in _scripts if "portalBuilder" in s), None)
        if _own:
            # Strip leading "pre:" / "post:" prefix if present
            _own = _own.split(":", 1)[-1].strip()
            _FW = os.path.dirname(os.path.dirname(os.path.abspath(_own)))
        else:
            # Fallback: derive from PROJECT_DIR (works for in-tree builds)
            _FW = scons_env.subst("$PROJECT_DIR")
    else:
        # Direct Python invocation — __file__ is available
        _FW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

    # The consuming project directory (equals _FW for in-tree framework builds).
    if project_dir is not None:
        _project = os.path.abspath(project_dir)
    elif scons_env is not None:
        _project = scons_env.subst("$PROJECT_DIR")
    else:
        _project = _FW

    # Ensure consumer include/ is on CPPPATH so #if __has_include("portal_assets/...")
    # inside modules/WebServer/WebServer.cpp always sees consumer-generated headers.
    if scons_env is not None:
        scons_env.AppendUnique(CPPPATH=[os.path.join(_project, "include")])

    # Assets are routed to a per-project include/portal_assets/ directory so that
    # two different consumers sharing one framework checkout never overwrite each
    # other's generated headers:
    #   - framework-sourced assets (web/portal, web/display, modules/*/web) go to
    #     the FRAMEWORK tree ($FW/include/portal_assets) — identical across all
    #     consumers, and reachable via each consumer's `-I <fw>/include`.
    #   - consumer-sourced assets ($PROJECT_DIR/web) go to the CONSUMER tree
    #     ($PROJECT_DIR/include/portal_assets) — reachable via the consumer's
    #     own `-I include` (and CPPPATH appended above).
    # For an in-tree framework build the two directories coincide.
    fw_out_dir = os.path.join(_FW, "include", "portal_assets")
    project_out_dir = os.path.join(_project, "include", "portal_assets")

    # Collect all source directories to scan, tagged by whether they belong to
    # the consuming project (True) or the framework (False).
    scan_dirs = [
        (os.path.join(_FW, "web/portal"), False),
        (os.path.join(_FW, "web/display"), False),
    ]

    modules_dir = os.path.join(_FW, "modules")
    if os.path.isdir(modules_dir):
        for mod in sorted(os.listdir(modules_dir)):
            mod_web = os.path.join(modules_dir, mod, "web")
            if os.path.isdir(mod_web):
                scan_dirs.append((mod_web, False))

    # Also scan the consuming project's web directory (downstream apps). In an
    # in-tree framework build _project == _FW and $FW/web holds only subdirs
    # (portal/, display/) with no top-level files, so the isfile() filter below
    # makes this a safe no-op there. realpath() normalisation guards against a
    # trailing slash / symlink causing a duplicate scan entry.
    project_web = os.path.join(_project, "web")
    already = {os.path.realpath(d) for d, _ in scan_dirs}
    if os.path.isdir(project_web) and os.path.realpath(project_web) not in already:
        scan_dirs.append((project_web, True))

    # filename -> (filepath, is_consumer). Collision detection is global: a
    # consumer asset whose basename clashes with a framework asset would produce
    # the same C symbol / include guard (ODR clash) even though they now land in
    # different directories, so it is still a hard error.
    seen_files = {}

    for s_dir, is_consumer in scan_dirs:
        if not os.path.exists(s_dir):
            continue
        for filename in sorted(os.listdir(s_dir)):
            if filename.startswith(".") or filename.lower().endswith(".md"):
                continue
            filepath = os.path.join(s_dir, filename)
            if not os.path.isfile(filepath):
                continue

            if filename in seen_files:
                print(f"ERROR: Basename collision detected for web asset '{filename}':")
                print(f"  First seen in: {seen_files[filename][0]}")
                print(f"  Duplicate in:  {filepath}")
                sys.exit(1)

            seen_files[filename] = (filepath, is_consumer)

    expected_fw_headers = set()
    expected_project_headers = set()

    if not seen_files:
        print("Warning: No web portal assets found across scan directories!")
    else:
        # Ensure output directories exist (only create what we will write to).
        made_dirs = set()

        # Files to process
        for filename, (filepath, is_consumer) in seen_files.items():
            out_dir = project_out_dir if is_consumer else fw_out_dir
            if out_dir not in made_dirs:
                os.makedirs(out_dir, exist_ok=True)
                made_dirs.add(out_dir)

            # Read the file
            with open(filepath, "rb") as f:
                data = f.read()

            # Deterministic gzip compression (mtime=0) so ETags and header bytes
            # never drift across builds when source bytes are unchanged.
            compressed = gzip.compress(data, mtime=0)

            # Content-derived ETag for HTTP conditional GET. Computed at build time
            # (zero runtime cost) over the compressed bytes, so it changes whenever
            # the asset changes — including across an OTA update, where the same URL
            # serves new content. Length is folded in for extra separation. The value
            # is stored WITH the surrounding quotes required by the HTTP ETag grammar.
            crc = zlib.crc32(compressed) & 0xFFFFFFFF
            # The HTTP ETag header value is a quoted string, e.g. "1a2b-3c4d5e6f".
            etag_value = f'"{len(compressed):x}-{crc:08x}"'
            # Escaped form for embedding inside a C string literal.
            etag_c_literal = etag_value.replace('"', '\\"')

            # Format the output header
            var_name = filename.replace(".", "_").replace("-", "_") + "_gz"
            out_filename = filename.replace(".", "_") + ".hpp"
            out_filepath = os.path.join(out_dir, out_filename)

            if is_consumer:
                expected_project_headers.add(out_filename)
            else:
                expected_fw_headers.add(out_filename)

            # Include guards based on filename
            guard = f"PORTAL_ASSETS_{var_name.upper()}_HPP"

            lines = [
                "/*",
                " * ESP32 App Foundation (c) 2026 CB Labs",
                " *",
                " * https://github.com/cblabs-org/esp32-app-foundation",
                " *",
                " * SPDX-License-Identifier: Apache-2.0",
                " *",
                f" * Module: include/portal_assets/{out_filename}",
                f" * Description: Auto-generated GZIP PROGMEM array for {filename}",
                " *",
                " * Exported Functions/Classes:",
                f" * - {var_name}: Gzipped byte array of {filename}",
                f" * - {var_name}_len: Length of the gzipped byte array",
                f" * - {var_name}_etag: HTTP ETag (quoted) for conditional GET",
                " */",
                "",
                f"#ifndef {guard}",
                f"#define {guard}",
                "",
                "#include <Arduino.h>",
                "",
                f"const size_t {var_name}_len = {len(compressed)};",
                f'const char {var_name}_etag[] = "{etag_c_literal}";',
                f"const uint8_t {var_name}[] PROGMEM = {{",
            ]

            hex_array = [f"0x{b:02x}" for b in compressed]
            for i in range(0, len(hex_array), 16):
                lines.append("    " + ", ".join(hex_array[i:i+16]) + ",")

            lines.extend(["};", "", f"#endif // {guard}", ""])
            header_text = "\n".join(lines)

            # Write-if-changed to preserve file mtime for incremental builds.
            write_needed = True
            if os.path.isfile(out_filepath):
                with open(out_filepath, "r", encoding="utf-8") as existing_f:
                    if existing_f.read() == header_text:
                        write_needed = False
            if write_needed:
                with open(out_filepath, "w", encoding="utf-8") as f:
                    f.write(header_text)

    # Prune stale headers so #if __has_include("portal_assets/...") reflects deletions.
    if os.path.realpath(project_out_dir) == os.path.realpath(fw_out_dir):
        _prune_stale_headers(fw_out_dir, expected_fw_headers | expected_project_headers)
    else:
        _prune_stale_headers(fw_out_dir, expected_fw_headers)
        _prune_stale_headers(project_out_dir, expected_project_headers)

    print("Web portal assets built successfully.")


if _scons_env is not None:
    build_web_portal(scons_env=_scons_env)
elif __name__ == "__main__":
    build_web_portal()

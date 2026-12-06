#!/usr/bin/env bash
# ESP32 App Foundation (c) 2026 CB Labs
#
# Script: scripts/generate_keys.sh
# Description: Generates an RSA-2048 key pair for OTA firmware signing.
#
#   The private key is AES-256 encrypted with a passphrase — you will be
#   prompted to set one during generation. The passphrase is never stored
#   anywhere; you will need it each time you sign a release.
#
#   The public key is embedded in the firmware for signature verification
#   and is safe to commit to the repository.
#
# Usage:
#   chmod +x scripts/generate_keys.sh
#   ./scripts/generate_keys.sh
#
# Prerequisites: openssl

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

PRIVATE_KEY="${PROJECT_ROOT}/private_key.pem"
PUBLIC_KEY="${PROJECT_ROOT}/public_key.pem"

# --- Guard: refuse to overwrite an existing private key ----------------------
if [[ -f "${PRIVATE_KEY}" ]]; then
    echo "ERROR: ${PRIVATE_KEY} already exists."
    echo "       Remove it manually if you want to regenerate the key pair."
    exit 1
fi

# --- Generate AES-256-encrypted RSA-2048 private key -------------------------
echo "Generating RSA-2048 private key (AES-256 encrypted)..."
echo "You will be prompted to set a passphrase. Store it securely — you will"
echo "need it every time you sign a release."
echo ""
openssl genrsa -aes256 -out "${PRIVATE_KEY}" 2048

# Lock down file permissions — readable only by owner
chmod 600 "${PRIVATE_KEY}"

# --- Extract public key -------------------------------------------------------
echo ""
echo "Extracting public key..."
openssl rsa -in "${PRIVATE_KEY}" -pubout -out "${PUBLIC_KEY}"

# --- Emit include/publicKey.hpp (const .rodata, null-terminated) --------------
PUBLIC_HEADER="${PROJECT_ROOT}/include/publicKey.hpp"
echo "Generating ${PUBLIC_HEADER}..."
python3 - "${PUBLIC_KEY}" "${PUBLIC_HEADER}" <<'PYEOF'
import sys

pem_path, out_path = sys.argv[1], sys.argv[2]
with open(pem_path, "rb") as f:
    data = f.read()
if not data.endswith(b"\x00"):
    data += b"\x00"

lines = []
for i in range(0, len(data), 12):
    chunk = ", ".join(f"0x{b:02x}" for b in data[i:i + 12])
    lines.append(f"  {chunk}")

body = ",\n".join(lines)
header = (
    "/*\n"
    " * ESP32 App Foundation (c) 2026 CB Labs\n"
    " *\n"
    " * https://github.com/cblabs-org/esp32-app-foundation\n"
    " *\n"
    " * SPDX-License-Identifier: Apache-2.0\n"
    " *\n"
    " * Module: include/publicKey.hpp\n"
    " * Description: Auto-generated RSA-2048 public key for OTA firmware signature\n"
    " *              verification. Generated from public_key.pem via scripts/generate_keys.sh.\n"
    " *              Null-terminated and const so ESP-IDF places it in flash .rodata.\n"
    " *\n"
    " * Exported Variables:\n"
    " * - public_key_pem:     Null-terminated PEM-encoded RSA public key in .rodata\n"
    " * - public_key_pem_len: Length of public_key_pem including null terminator\n"
    " */\n"
    "#pragma once\n\n"
    "const unsigned char public_key_pem[] = {                ///< PEM-encoded RSA-2048 OTA signing public key\n"
    f"{body}\n"
    "};\n"
    "const unsigned int public_key_pem_len = sizeof(public_key_pem); ///< Length of public_key_pem in bytes (including null terminator)\n"
)

with open(out_path, "w", encoding="utf-8") as f:
    f.write(header)
PYEOF

# --- Print instructions -------------------------------------------------------
cat <<EOF

Keys generated:
  private_key.pem       — AES-256 encrypted, KEEP SECRET, never commit to git
  public_key.pem        — raw PEM public key
  include/publicKey.hpp — const null-terminated .rodata header (commit to git)

To sign a release (passphrase will be prompted):
  python3 scripts/deploy_release.py --tag vX.X.X --local --private-key private_key.pem
EOF

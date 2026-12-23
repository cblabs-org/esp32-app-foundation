import argparse
import json
import os
import subprocess
import sys

_SCRIPTS_DIR = os.path.dirname(os.path.abspath(__file__))
if _SCRIPTS_DIR not in sys.path:
    sys.path.insert(0, _SCRIPTS_DIR)

from semver_tags import CHANNELS, channel_rank, parse_tag  # noqa: E402

DEFAULT_REPO = "cblabs-org/esp32-app-foundation-releases"


def fetch_page(per_page, page, repo=DEFAULT_REPO):
    # Fetch from GH API without GITHUB_TOKEN to avoid 'Bad credentials' on public endpoints.
    env = {k: v for k, v in os.environ.items() if k != "GITHUB_TOKEN"}
    endpoint = f"/repos/{repo}/releases?per_page={per_page}&page={page}"
    result = subprocess.run(
        ["gh", "api", endpoint],
        capture_output=True,
        text=True,
        env=env,
    )
    if result.returncode != 0:
        # Check if it's just an empty array or an error
        if result.stdout.strip() == "[]":
            return []
        print(f"GH API Error: {result.stderr}", file=sys.stderr)
        return None
    return json.loads(result.stdout)

def simulate_ota(local_tag, target_channel='dev', per_page=1, max_pages=20, repo=DEFAULT_REPO):
    current_version = parse_tag(local_tag)
    if current_version is None:
        raise ValueError(f"Invalid local SemVer tag: {local_tag!r}")
    floor = channel_rank(target_channel)
    
    best_ver = None
    best_tag = None
    stop_scanning = False
    
    print(f"=== OTA Simulation ===")
    print(f"Target Repo   : {repo}")
    print(f"Local version : {local_tag}")
    print(f"Target Channel: {target_channel} (floor value {floor})")
    print(f"Pagination    : per_page={per_page}, max_pages={max_pages}\n")
    
    for page in range(1, max_pages + 1):
        if stop_scanning:
            break
            
        print(f"--> Requesting page {page}...")
        releases = fetch_page(per_page, page, repo=repo)
        
        if releases is None or len(releases) == 0:
            print(f"    Empty page {page} — stopping scan")
            break
            
        for r in releases:
            tag_name = r.get('tag_name', '')
            if not tag_name: continue
            
            is_pre = r.get('prerelease', False)
            
            # EXIT 1: Hit stable release
            if not is_pre:
                print(f"    Hit stable {tag_name} in scan — stopping (page {page})")
                stop_scanning = True
                break
                
            candidate = parse_tag(tag_name)
            if candidate is None:
                print(f"    Skipping non-SemVer tag {tag_name}")
                continue

            # Floor check (e.g. if we want beta, we ignore dev)
            if candidate.channel_rank < floor:
                print(f"    Skipping {tag_name} — does not meet floor '{target_channel}'")
                continue
                
            # EXIT 2: Found an acceptable prerelease that beats best candidate
            # Notice we do NOT stop scanning here anymore!
            if best_tag is None or candidate > best_ver:
                print(f"    Found better prerelease {tag_name} (page {page})")
                best_ver = candidate
                best_tag = tag_name
                
    print(f"\n=== Scan Result ===")
    if best_tag is None:
        print("No acceptable releases found.")
    else:
        is_newer = (best_ver > current_version)
        print(f"Best remote release : {best_tag}")
        if is_newer:
            print(f"Action: UPDATE AVAILABLE! ({local_tag} -> {best_tag})")
        else:
            print(f"Action: No update needed. Local {local_tag} is >= remote {best_tag}")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Simulate ESP32 OTA pagination logic")
    parser.add_argument("--local", default="v0.0.11-dev.11", help="Current local version tag")
    parser.add_argument("--channel", default="dev", choices=CHANNELS, help="Target channel")
    parser.add_argument("--per-page", type=int, default=1, help="Results per page")
    parser.add_argument("--pages", type=int, default=20, help="Max pages to scan")
    parser.add_argument("--repo", default=DEFAULT_REPO, help=f"GitHub repo slug (default: {DEFAULT_REPO})")
    
    args = parser.parse_args()
    simulate_ota(args.local, args.channel, args.per_page, args.pages, repo=args.repo)

#!/usr/bin/env python3
"""Enforce Salts as the only CMeta/ACE/CFlow source owner.

Source trees migrated to qigao/salts-core or qigao/crypto must not be
retained as unbuilt fallbacks, aliases, manifests or dormant test harnesses.
"""
from pathlib import Path
import argparse
import json
import re

ROOT = Path(__file__).resolve().parents[1]
MIGRATED = (
    "platform", "concurrency", "coroutine", "native-io", "cnet",
    "unicode", "idna", "cserde", "tinytest", "asn1", "uri",
    "vendor", "utils", "component", "component-plugin",
    "simd",
)
for name in MIGRATED:
    if (ROOT / name).exists():
        raise SystemExit(f"Duplicate native ownership in Salts: {name}")
for name in ("vcpkg.json", "vcpkg-configuration.json"):
    if (ROOT / name).exists():
        raise SystemExit(f"Obsolete dependency/compatibility manifest: {name}")
for name in ("ace/include/salts", "plugin/include/salts"):
    if (ROOT / name).exists():
        raise SystemExit(f"Repository-owned header restored under Core namespace: {name}")
project = json.loads((ROOT / "slate.json").read_text(encoding="utf-8"))
if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", project["version"]):
    raise SystemExit("Missing versioned CMeta project identity")
retained = {"cmeta", "cflow", "cstl", "ace", "plugin", "tinymock"}
if set(project["modules"]) != retained:
    raise SystemExit("Slate product modules differ from the CMeta source owners")
for owner in sorted(retained):
    path = ROOT / owner / "module.json"
    manifest = json.loads(path.read_text(encoding="utf-8"))
    names = list(manifest.get("targets", {}))
    if "kind" in manifest:
        names.append(manifest["name"])
    if not names or any(name != "tinymock" and not name.startswith("cmeta_") for name in names):
        raise SystemExit(f"Unexpected product target in {path}: {names}")

sdks = json.loads((ROOT / "slates/Sdks.json").read_text(encoding="utf-8"))
if sdks["name"] != "cnet" or not sdks["testOnly"]:
    raise SystemExit("The CNet dependency must be test-only")

argparse.ArgumentParser(description="Check CMeta source ownership").parse_args()

print("PASS: sole native Core and sole CMeta/ACE/CFlow source ownership")

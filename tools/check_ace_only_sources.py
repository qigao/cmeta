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
if not sdks["targets"]["salts_cnet"]["testOnly"]:
    raise SystemExit("The CNet dependency must be test-only")

def verify_core_owner(core: Path) -> None:
    """Ensure all removed native files have one source owner, never shims."""
    required = (
        "core/src/cmeta_buffer.c",
        "platform/src/c11_threads.c",
        "concurrency/src/disruptor.c",
        "coroutine/src/coro.c",
        "native-io/src/native_io.c",
        "cnet/src/cnet_owner.c",
        "cnet/src/cnet_ipc.c",
        "sctp/src/sctp_session.c",
        "uri/src/uri_parser.c",
        "unicode/src/salts_unicode_case.c",
        "idna/src/salts_idna.c",
        "cserde/src/reader.c",
        "tinytest/src/tinytest.c",
        "asn1/src/reader.c",
        "fs/src/fs_root.c",
        "process/src/process.c",
        "core/include/vstr.h",
        "cmake/SaltsCoreConfig.cmake.in",
    )
    for name in required:
        if not (core / name).is_file():
            raise SystemExit(f"Native implementation absent from sole Core owner: {name}")
    vstr = (core / "core/include/vstr.h").read_text(encoding="utf-8")
    if "CMETA_" in vstr or re.search(r"#\s*include\s*[<\"]cmeta[/>\"]", vstr):
        raise SystemExit("Native borrowed vstr must not depend on CMeta reflection")
    c = (core / "CMakeLists.txt").read_text(encoding="utf-8")
    if "NAMESPACE Salts::" not in c or "add_library(Salts::CNet ALIAS" not in (
        core / "cnet/CMakeLists.txt"
    ).read_text(encoding="utf-8"):
        raise SystemExit("Canonical Salts:: native target owners missing from Core")

parser = argparse.ArgumentParser(description="Fail-closed Salts ACE/Core source closure")
parser.add_argument("--core-root", type=Path,
                    help="Checked-out legacy qigao/salts-core source root")
arguments = parser.parse_args()
if arguments.core_root is not None:
    verify_core_owner(arguments.core_root.resolve())

print("PASS: sole native Core and sole CMeta/ACE/CFlow source ownership")

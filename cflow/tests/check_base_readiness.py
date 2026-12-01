"""Run the readiness test against headers from the selected SaltsBase release."""

from pathlib import Path
import re
import subprocess
import sys


def main(source: str, version: str, program: str) -> int:
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("SALTS_BASE_VERSION must select an exact SDK version")
    git = ["git", "-C", str(Path(source).resolve())]
    actual = subprocess.check_output([*git, "rev-parse", "HEAD^{tree}"])
    selected = subprocess.check_output([*git, "rev-parse", f"v{version}^{{tree}}"])
    if actual != selected:
        raise ValueError("SALTS_BASE_SOURCE_ROOT must match the selected Base release tree")
    subprocess.run(
        [*git, "diff", "--quiet", "HEAD", "--", "native-io/src/readiness"], check=True
    )
    return subprocess.run([program]).returncode


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))

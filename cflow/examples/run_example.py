"""Keep exit 77 as the examples' explicit unsupported-platform result."""

import subprocess
import sys


result = subprocess.run(sys.argv[1:])
if result.returncode == 77:
    print("SKIP: this platform does not support the example")
    sys.exit(0)
sys.exit(result.returncode)

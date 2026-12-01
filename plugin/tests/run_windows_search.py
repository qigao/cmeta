"""Stage the Windows plugin test with a separate application directory."""

from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main(root: Path, program: Path, dependency: Path, private: Path, registered: Path) -> int:
    private_dir = root / "private-plugin"
    registered_dir = root / "registered-plugin"
    if private_dir.exists():
        shutil.rmtree(private_dir)
    if registered_dir.exists():
        shutil.rmtree(registered_dir)
    private_dir.mkdir(parents=True, exist_ok=True)
    registered_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(dependency, private_dir)
    shutil.copy2(private, private_dir)
    shutil.copy2(registered, registered_dir)

    # The application directory must not contain the fixture dependency.
    # Otherwise default DLL lookup could succeed without AddDllDirectory.
    fixtures = {dependency.name, private.name, registered.name}
    with tempfile.TemporaryDirectory(dir=root) as application:
        executable = Path(shutil.copy2(program, application))
        for library in program.parent.glob("*.dll"):
            if library.name not in fixtures:
                shutil.copy2(library, application)
        return subprocess.run([str(executable)], cwd=root).returncode


if __name__ == "__main__":
    sys.exit(main(*(Path(arg) for arg in sys.argv[1:])))

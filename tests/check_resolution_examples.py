"""Check the standalone symbol inspection examples and their exit statuses."""

from pathlib import Path
import subprocess
import sys


def run(executable, arguments, status):
    result = subprocess.run([executable, *arguments], capture_output=True, text=True, check=False)
    if result.returncode != status:
        raise AssertionError(f"{arguments}: expected exit {status}, got {result.returncode}\n{result.stderr}")
    return result


def main():
    executable = str(Path(sys.argv[1] if len(sys.argv) > 1 else "build/resolve-example").resolve())
    scopes = run(executable, ["examples/phase2_scopes.bminor", "9", "15"], 0)
    assert scopes.stderr.count("[shadowing]") == 2
    assert scopes.stderr.count("[unused-variable]") == 1
    assert "visible: main next value\n" in scopes.stdout
    hovered = scopes.stdout.split("at-position: ")[1]
    assert "type=boolean declared=8:9" in hovered

    errors = run(executable, ["examples/phase2_resolution_errors.bminor"], 1)
    assert errors.stderr.count("[duplicate-declaration]") == 1
    assert errors.stderr.count("[undefined-symbol]") == 3
    assert "reference 6:11 read" in errors.stdout

    recovery = run(executable, ["examples/phase2_recovery.bminor"], 1)
    assert recovery.stderr.count("parser error") == 2
    assert recovery.stderr.count("[undefined-symbol]") == 1
    assert "reference 5:11 read" in recovery.stdout

    for arguments in ([], ["nonexistent.bminor"],
                      ["examples/phase2_scopes.bminor", "0", "1"],
                      ["examples/phase2_scopes.bminor", "bad", "1"]):
        run(executable, arguments, 2)
    print("Resolution examples and exit statuses passed")


if __name__ == "__main__":
    main()

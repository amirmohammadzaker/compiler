import re
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory


def test_unicode_path(executable):
    with TemporaryDirectory(prefix="bminor-cli-") as directory:
        folder = Path(directory) / "نمونه ورودی"
        folder.mkdir()
        source = folder / "آزمایش فایل.bminor"
        original = b"value: integer = 42;\r\n"
        source.write_bytes(original)

        ansi = subprocess.run(
            [executable, "--ansi", source], capture_output=True, timeout=10
        )
        assert ansi.returncode == 0, ansi.stderr
        assert re.sub(rb"\x1b\[[0-9;]*m", b"", ansi.stdout) == original

        html = subprocess.run(
            [executable, "--html", source.name], cwd=folder, capture_output=True, timeout=10
        )
        assert html.returncode == 0, html.stderr
        assert b'<span class="name">value</span>' in html.stdout

        source.write_bytes(b"@\n")
        invalid = subprocess.run(
            [executable, "--html", source], capture_output=True, timeout=10
        )
        assert invalid.returncode == 1
        assert source.name in invalid.stderr.decode("utf-8")
        assert b":1:1: lexer error:" in invalid.stderr


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Usage: python tests/cli_tests.py BMINOR_EXECUTABLE")
    test_unicode_path(Path(sys.argv[1]).resolve())

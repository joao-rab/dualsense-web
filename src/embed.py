# SPDX-License-Identifier: GPL-3.0-or-later

from pathlib import Path
import sys


source, destination = map(Path, sys.argv[1:])
html = source.read_bytes()
rows = [
    "    " + ", ".join(f"0x{value:02x}" for value in html[start:start + 16]) + ","
    for start in range(0, len(html), 16)
]
destination.write_text(
    "/* SPDX-License-Identifier: GPL-3.0-or-later */\n"
    "static const char dashboard_html[] = {\n" + "\n".join(rows) + "\n    0\n};\n",
    encoding="ascii",
)

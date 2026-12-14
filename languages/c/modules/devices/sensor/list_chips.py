"""Writes the list of chips in inc/sensor_chips.h from the files in src/chips/."""
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent


def main() -> None:
    names = sorted({name for path in (HERE / "src" / "chips").glob("*.c")
                    for name in re.findall(r"^const sensor_chip_tst sensor_(\w+)_st ", path.read_text(encoding="utf-8"), re.M)})
    lines, line = [], "   "
    for name in names:
        if len(line) + len(name) > 110:
            lines.append(line)
            line = "   "
        line += f" X({name})"
    header = HERE / "inc" / "sensor_chips.h"
    text = header.read_text(encoding="utf-8")
    text = re.sub(r"(#define SENSOR_CHIP_LIST\(X\) \\\n).*?(#endif)", lambda m: m[1] + " \\\n".join([*lines, line]) + "\n" + m[2], text, count=1, flags=re.S)
    header.write_text(text, encoding="utf-8")
    print(f"{header.name}: {len(names)} chips")


if __name__ == "__main__":
    main()

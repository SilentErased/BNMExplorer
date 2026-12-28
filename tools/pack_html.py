from pathlib import Path
import re
import sys
import zlib


def pack_html(source, target):
    text = source.read_text(encoding="utf-8")
    parts = re.findall(r'const char k_html_([ab])\[\] = R"HTML\((.*?)\)HTML";', text, re.S)
    if [name for name, _ in parts] != ["a", "b"]:
        raise ValueError("Expected the two HTML sections surrounding the assembly count")
    prefix, suffix = (part.encode("utf-8") for _, part in parts)
    data = prefix + suffix
    compressed = zlib.compress(data, level=9)
    rows = [",".join(map(str, compressed[i:i + 32])) for i in range(0, len(compressed), 32)]
    generated = (
        f"constexpr size_t assembly_offset = {len(prefix)};\n"
        f"constexpr size_t page_size = {len(data)};\n"
        "constexpr unsigned char page_data[] = {\n"
        + ",\n".join(rows) + "\n};\n"
    )
    target.write_bytes(generated.encode("ascii"))


if __name__ == "__main__":
    pack_html(Path(sys.argv[1]), Path(sys.argv[2]))

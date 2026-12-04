"""Convert the ELF/i386 GNU-as sources of share/perf to something MinGW's
PE/COFF assembler accepts: drop ELF-only directives (.type, .size, .ident,
.note sections). Symbol underscores are added afterwards with objcopy."""
import re
import sys

src, dst = sys.argv[1], sys.argv[2]
out = []
skip_section = False
with open(src, encoding="latin-1") as f:
    for line in f:
        s = line.strip()
        if re.match(r"\.(type|size|ident)\b", s):
            continue
        if re.match(r"\.section\s+\.note", s):
            skip_section = True
            continue
        if skip_section and re.match(r"\.(text|data|bss|section)\b", s):
            skip_section = False
        if skip_section:
            continue
        line = re.sub(r"^(\s*\.section\s+\.rodata)[^\n]*", r"\1", line)
        out.append(line)
with open(dst, "w", encoding="latin-1") as f:
    f.writelines(out)

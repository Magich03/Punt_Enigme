"""Flattens this tree's shader sources (src/materialsystem/stdshaders/*.fxc) into self-contained
files (every #include "..." inlined once, like the PUNT shader shards) and stages them in
game/platform/shaders/src. shaderapidx9 compiles a combo from these at run time when the shipped
.vcs file does not contain it (a combo fxc_prep skipped), instead of failing to set the shader.

usage: python tools/flatten_shader_sources.py
"""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[3]
SRC = ROOT / 'src/materialsystem/stdshaders'
SEARCH = [SRC, ROOT / 'src/public', ROOT / 'src/public/materialsystem', ROOT / 'src/materialsystem']
OUT = ROOT / 'game/platform/shaders/src'
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)


def find(name, here):
    for base in [here] + SEARCH:
        p = base / name
        if p.exists():
            return p
    return None


def flatten(path, seen, missing):
    text = path.read_text(encoding='latin-1')

    def repl(m):
        target = find(m.group(1), path.parent)
        if target is None:
            missing.add(m.group(1))
            return m.group(0)
        key = target.resolve()
        if key in seen:
            return '// (already included) ' + m.group(1)
        seen.add(key)
        return f'// ---- begin {m.group(1)}\n' + flatten(target, seen, missing) + f'\n// ---- end {m.group(1)}'
    return INCLUDE.sub(repl, text)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    count, missing = 0, set()
    for fxc in sorted(SRC.glob('*.fxc')):
        text = flatten(fxc, set(), missing)
        (OUT / fxc.name.lower()).write_text(text, encoding='latin-1', newline='\n')
        count += 1
    print(f'{count} shader sources -> {OUT}')
    if missing:
        print('unresolved includes:', ', '.join(sorted(missing)))


if __name__ == '__main__':
    main()

"""Publish built game binaries and shader sources under the project game directory."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import sys
import time

ROOT = Path(__file__).resolve().parents[3]
GAME = ROOT / 'game'
MANIFEST = ROOT / 'src/build/runtime-staging.json'
LOCK = ROOT / 'src/build' / 'publish.lck'


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists():
        target.chmod(stat.S_IREAD | stat.S_IWRITE)
    # Write a new file and swap it in: copying over the old one would also change every hardlink
    # to it (game\bin files can be hardlinked into other staged trees such as build\punt\testgame).
    temporary = target.with_name(target.name + '.publishing')
    for attempt in range(10):
        try:
            shutil.copy2(source, temporary)
            os.replace(temporary, target)
            return
        except PermissionError:
            if attempt == 9:
                temporary.unlink(missing_ok=True)
                raise
            time.sleep(0.5)


def locked(action):
    """MSBuild nodes share a staging directory and a manifest across both platforms."""
    import msvcrt
    LOCK.parent.mkdir(parents=True, exist_ok=True)
    # Lock a byte in a persistent file. Windows releases the lock even if a node crashes.
    with LOCK.open('a+b') as handle:
        handle.seek(0)
        for attempt in range(600):
            try:
                msvcrt.locking(handle.fileno(), msvcrt.LK_NBLCK, 1)
                break
            except OSError:
                if attempt == 599:
                    raise
                time.sleep(0.1)
        try:
            return action()
        finally:
            handle.seek(0)
            msvcrt.locking(handle.fileno(), msvcrt.LK_UNLCK, 1)


def record(entries):
    data = json.loads(MANIFEST.read_text()) if MANIFEST.is_file() else {'files': []}
    files = {item['destination']: item for item in data.get('files', [])}
    for source, target in entries:
        relative = str(target.relative_to(ROOT))
        files[relative] = {'source': str(source), 'destination': relative, 'origin': 'source-built',
                           'sha256': digest(target), 'bytes': target.stat().st_size}
    data['files'] = list(files.values())
    data['published_by'] = 'devtools/punt/publish.py (Visual Studio post-build)'
    MANIFEST.parent.mkdir(parents=True, exist_ok=True)
    temporary = MANIFEST.with_suffix('.tmp')
    temporary.write_text(json.dumps(data, indent=2))
    os.replace(temporary, MANIFEST)


def main():
    if len(sys.argv) != 3:
        raise SystemExit('usage: publish.py <built target> <destination directory under game>')
    source = Path(sys.argv[1]).resolve(strict=True)
    destination = Path(sys.argv[2]).resolve()
    if not destination.is_relative_to(GAME.resolve()):
        raise SystemExit(f'publish: refusing to publish outside {GAME}: {destination}')
    entries = []
    for candidate in (source, source.with_suffix('.pdb'), source.with_suffix('.map')):
        if candidate.is_file():
            target = destination / candidate.name
            try:
                copy(candidate, target)
            except PermissionError as error:
                raise SystemExit(f'Publishing {candidate.name} failed: {target}: {error}. '
                                 'Check file permissions and whether the game or an SDK tool has it open.')
            if digest(candidate) != digest(target):
                raise SystemExit(f'Publishing {candidate.name} failed: source and destination hashes differ.')
            entries.append((candidate, target))
    if source.name.lower() == 'hammer.exe':
        alias = destination / 'blacksmith.exe'
        copy(source, alias)
        entries.append((source, alias))
        profile = GAME / 'bin' / 'CmdSeqDefault.wc'
        if destination.name.lower() == 'x64' and profile.is_file():
            original = rb'$exedir\bin\vbspinfo.exe'
            native = rb'$exedir\bin\x64\vbspinfo.exe'
            data = profile.read_bytes().replace(original.ljust(260, b'\0'), native.ljust(260, b'\0'))
            staged = ROOT / 'src/build/x64' / profile.name
            staged.parent.mkdir(parents=True, exist_ok=True)
            staged.write_bytes(data)
            copy(staged, destination / staged.name)
            entries.append((staged, destination / staged.name))
    if source.name.lower() == 'stdshader_dx9.dll':
        sys.dont_write_bytecode = True
        from flatten_shader_sources import SRC, flatten
        staged = ROOT / 'src/build' / 'shader-sources'
        staged.mkdir(parents=True, exist_ok=True)
        shared_sources = ('vertexlit_and_unlit_generic_vs20.fxc',
                          'vertexlit_and_unlit_generic_bump_vs20.fxc',
                          'vertexlit_and_unlit_generic_bump_ps2x.fxc')
        shaders = list(SRC.glob('punt_*.fxc')) + [SRC / name for name in shared_sources]
        for shader in sorted(shaders):
            missing = set()
            text = flatten(shader, set(), missing)
            if missing:
                raise SystemExit(f'Publishing {shader.name} failed: missing includes {sorted(missing)}')
            flattened = staged / shader.name.lower()
            flattened.write_text(text, encoding='latin-1', newline='\n')
            target = GAME / 'platform' / 'shaders' / 'src' / flattened.name
            copy(flattened, target)
            if digest(flattened) != digest(target):
                raise SystemExit(f'Publishing {shader.name} failed: source and destination hashes differ.')
            entries.append((flattened, target))
    record(entries)
    print(f'Published {source.name} -> {destination.relative_to(ROOT)}')


if __name__ == '__main__':
    locked(main)

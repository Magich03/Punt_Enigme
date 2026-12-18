"""Run protoc, replacing generated C++ files only when their contents change."""
from pathlib import Path
import shutil
import subprocess
import sys
import uuid


def main(arguments):
    if not arguments:
        raise SystemExit('usage: protoc_incremental.py <protoc.exe> <protoc arguments>')
    command = list(arguments)
    outputs = [i for i, value in enumerate(command) if value.startswith('--cpp_out=')]
    if len(outputs) != 1:
        raise SystemExit('Exactly one --cpp_out=<directory> is required.')
    index = outputs[0]
    destination = Path(command[index].split('=', 1)[1]).resolve()
    destination.mkdir(parents=True, exist_ok=True)
    temporary = destination.parent / ('protoc-' + uuid.uuid4().hex)
    temporary.mkdir()
    try:
        command[index] = '--cpp_out=' + str(temporary)
        result = subprocess.run(command)
        if result.returncode:
            return result.returncode
        for generated in Path(temporary).rglob('*'):
            if not generated.is_file():
                continue
            target = destination / generated.relative_to(temporary)
            if target.is_file() and target.read_bytes() == generated.read_bytes():
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(generated, target)
    finally:
        if temporary.resolve().parent != destination.parent.resolve() or temporary.is_symlink():
            raise RuntimeError('Unexpected temporary output location: ' + str(temporary))
        shutil.rmtree(temporary)
    return 0


if __name__ == '__main__':
    raise SystemExit(main(sys.argv[1:]))

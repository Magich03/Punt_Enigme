"""Reuse matching Visual Studio caches and regenerate moved build directories."""
import json
import os
from pathlib import Path
import re
import subprocess


CMAKE = Path(__file__).resolve().parents[1] / 'cmake/bin/cmake.exe'


def generator_arguments(build_directory, platform):
    cache = Path(build_directory) / 'CMakeCache.txt'
    fresh = []
    if cache.is_file():
        saved = cache.read_text(encoding='utf-8')
        directory = re.search(r'^CMAKE_CACHEFILE_DIR:INTERNAL=(.*)$', saved, re.M)
        if not directory or Path(directory[1]).resolve() != cache.parent.resolve():
            fresh = ['--fresh']
    if cache.is_file() and not fresh:
        values = dict(re.findall(r'^(CMAKE_GENERATOR(?:_PLATFORM)?):[^=]+=(.*)$',
                                 saved, re.M))
        generator = values.get('CMAKE_GENERATOR', '')
        if not generator.startswith('Visual Studio ') or values.get('CMAKE_GENERATOR_PLATFORM') != platform:
            raise RuntimeError(f'{cache} is not a Visual Studio {platform} cache; use a separate build directory.')
        return ['-G', generator, '-A', platform]

    vswhere = Path(os.environ.get('ProgramFiles(x86)', 'C:/Program Files (x86)')) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    installations = json.loads(subprocess.check_output([
        str(vswhere), '-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
        '-format', 'json', '-utf8'], encoding='utf-8-sig'))
    generators = json.loads(subprocess.check_output([CMAKE, '-E', 'capabilities'], text=True))['generators']
    supported = {int(match[1]): entry['name'] for entry in generators
                 if (match := re.match(r'Visual Studio (\d+) ', entry['name'])) and int(match[1]) >= 17}
    installations.sort(key=lambda item: tuple(map(int, item['installationVersion'].split('.'))), reverse=True)
    for installation in installations:
        major = int(installation['installationVersion'].split('.')[0])
        if major in supported and installation.get('isComplete', False):
            return [*fresh, '-G', supported[major], '-A', platform, '-T', 'v143',
                    '-DCMAKE_GENERATOR_INSTANCE=' + installation['installationPath']]
    raise RuntimeError('No installed Visual Studio 2022 or newer C++ toolchain is supported by this CMake. Install C++ tools or update CMake.')


def configure(source, build_directory, *options, platform='Win32'):
    arguments = generator_arguments(build_directory, platform)
    subprocess.run([CMAKE, '-S', str(source), '-B', str(build_directory), *arguments,
                    '-DCMAKE_SUPPRESS_REGENERATION=ON', *options], check=True)

"""Clean standalone and reference builds from an existing extraction alone."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from assets import read_parts
from rom_code import INDEX
from rom_assets import BOOT_SUMS, RUNTIME_COPIES
from link_assets import EXCLUDED

FRAMES = (400, 2200, 2740, 3349)
EARLY = (2, 3, 40, 83, 84)
LENGTH = FRAMES[-1]+1


def build(root, parts, port):
    root.mkdir()
    shutil.copy('Makefile', root)
    # Do not copy generated files, the base cartridge or user settings.
    omit = ['__pycache__', '*.o', 'blocks.c']
    if port:
        omit.extend(['z80.c', 'z80_exec.h', 'trace.py'])
    for folder in ('src', 'include', 'data', 'tools'):
        shutil.copytree(folder, root/folder, ignore=shutil.ignore_patterns(*omit))
    target = 'port-assets' if port else 'build-assets'
    env = {k: v for k, v in os.environ.items()
           if not k.startswith(('DB4A_', 'MAKE')) and k not in ('MFLAGS', 'ART', 'ROM', 'PYTHONPATH')}
    cmd = ['make', '-j4', target, 'ASSET_DIR='+str(parts)]
    proc = subprocess.run(cmd, cwd=root, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, timeout=300)
    if proc.returncode:
        sys.stderr.write(proc.stdout[-4000:])
        proc.check_returncode()
    binary = 'build/db4a-port' if port else 'build/db4a'
    assert (root/(binary+'-sdl')).is_file() or (root/(binary+'-sdl.exe')).is_file()
    assert not (root/'roms').exists()
    for filename in ('build/codemap.json', 'src/gen/blocks.c', 'build/blocks.o', 'build/z80.o'):
        assert (root/filename).exists() == (not port), filename
    image = 'build/db4a-assets.bin'
    if port:
        assert not list((root/'build').glob('*.bin'))
        assert not (parts/'code').exists()
        assert not (parts/'system/header.bin').exists()
        # Run a copy alone, with no ROM, assets, source tree or data files
        # in its working directory. Both executables must omit the image.
        isolated = root/'isolated'
        isolated.mkdir()
        for suffix in ('', '-sdl'):
            exe = root/(binary+suffix)
            if not exe.exists():
                exe = exe.with_suffix('.exe')
            contents = exe.read_bytes()
            assert b'hal_set_rom' not in contents and b'<rom>' not in contents
        executable = root/binary
        if not executable.exists():
            executable = executable.with_suffix('.exe')
        shutil.copy2(executable, isolated/executable.name)
        binary = str(isolated/executable.name)
        root = isolated
    else:
        assert (root/image).read_bytes() == (root/'build/db4a-stock.bin').read_bytes() == read_parts(parts)

    env.update(DB4A_MOUSE='0', DB4A_WIDE='320', DB4A_TALL='224', DB4A_SKIPINTRO='0',
               DB4A_PRESS='2400:start', DB4A_SHOTS=','.join(map(str, FRAMES)),
               DB4A_PPM='screen', DB4A_RAMDUMP='1', DB4A_SAVE_AT='3200:boot.state')
    if not port:
        env.update(DB4A_NATIVE='0', DB4A_DRIVER='stock')
    cmd = [binary] if port else [binary, image]
    for n in EARLY:
        subprocess.run([*cmd, str(n+1)], cwd=root, check=True, timeout=30, stdout=subprocess.DEVNULL,
                       env=dict(env, DB4A_SAVE_AT=f'{n}:early{n}.state'))
    proc = subprocess.run([*cmd, str(LENGTH)], cwd=root, env=env,
                          capture_output=True, text=True, timeout=120, check=True)
    assert f'frames simulated  : {LENGTH} ' in proc.stdout
    assert 'invariants        : all clean' in proc.stdout
    print(f'{target} built both frontends and ran {LENGTH} frames', flush=True)


def check(folder, temp):
    read_parts(folder)
    # Restrict the input to the files needed to build. This excludes
    # the derived previews, exported PNGs and any obsolete files.
    parts = temp/'input parts'
    manifest = json.loads((folder/'manifest.json').read_text())
    names = [part['path'] for part in manifest['parts'] if part['kind'] not in EXCLUDED]
    for name in ['manifest.json', INDEX, BOOT_SUMS, *RUNTIME_COPIES, *names]:
        if Path(name).is_absolute() or '..' in Path(name).parts:
            raise ValueError('invalid part name')
        (parts/name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(folder/name, parts/name)
    port, reference = temp/'port', temp/'reference'
    build(port, parts, True)
    # Only the reference gets executable spans, headers and padding.
    build(reference, folder.resolve(), False)
    for name in ['boot.state', *(f'early{n}.state' for n in EARLY),
                 *(f'screen.{f}.{ext}' for f in FRAMES for ext in ('ppm', 'ram'))]:
        data = (port/'isolated'/name).read_bytes()
        assert data and data == (reference/name).read_bytes(), name
    print('Isolated executable matches reference RAM, pictures and save state without a cartridge.')


if __name__ == '__main__':
    with TemporaryDirectory() as work:
        check(Path(sys.argv[1]), Path(work).resolve())

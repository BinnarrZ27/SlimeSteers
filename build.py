"""Build SlimeSteers.asi locally. No install step or game directory access."""
from pathlib import Path
import subprocess, sys, tempfile, struct
root = Path(__file__).resolve().parent
def save_binary(data, off, path):
    # Normalize the PE COFF link time so clean builds compare byte for byte.
    result = bytearray(data)
    struct.pack_into('<I', result, off + 8, 0)
    path.write_bytes(result)

(root/'payload').mkdir(exist_ok=True)
with tempfile.TemporaryDirectory() as temp:
    target = Path(temp) / 'SlimeSteers.asi'
    subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-target',
                    'x86_64-windows-gnu', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-Wno-cast-function-type-mismatch', '-shared', '-s', '-I'+str(root/'source'),
                    str(root/'source/plugin.c'), str(root/'source/plugin.rc'), '-o', str(target),
                    '-luser32', '-ldinput8', '-ldxguid'], cwd=temp, check=True)
    data=target.read_bytes()
    off=struct.unpack_from('<I',data,60)[0]
    assert data[off:off+6]==b'PE\0\0\x64\x86'
    assert struct.unpack_from('<H',data,off+22)[0]&0x2000
    assert struct.unpack_from('<I',data,off+40)[0]!=0
    assert b'DirectInput8Create' in data and b'SDL_AttachVirtualJoystick' in data
    save_binary(data,off,root/'payload/SlimeSteers.asi')
    print('PASS Windows x64 DLL, entry point, DirectInput and SDL symbols')
    ui=Path(temp)/'Slime Steers.exe'
    subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-target',
                    'x86_64-windows-gnu', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-Wno-unused-function', '-Wl,--subsystem,windows', '-s',
                    str(root/'source/center.c'),str(root/'source/slime.rc'), '-o', str(ui),
                    '-luser32', '-lgdi32','-lgdiplus', '-ldinput8', '-ldxguid'],cwd=temp,check=True)
    data=ui.read_bytes()
    off=struct.unpack_from('<I',data,60)[0]
    assert data[off:off+6]==b'PE\0\0\x64\x86'
    assert struct.unpack_from('<H',data,off+24+68)[0]==2
    (root/'payload').mkdir(exist_ok=True)
    save_binary(data,off,root/'payload'/ui.name)
    print('PASS Windows x64 GUI')

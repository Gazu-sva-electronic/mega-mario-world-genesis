"""Run a SNES ROM headlessly through the local Snes9x libretro core.

Usage: python snes_run.py <rom> <frames> [--keys file.py] [--shot frame ...] [--out dir]
"""
import argparse, ctypes, os, sys
sys.argv_saved = sys.argv
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lr_run.py'), encoding='utf-8').read().split("def main():")[0]
exec(src)
ap = argparse.ArgumentParser()
ap.add_argument('rom')
ap.add_argument('frames', type=int)
ap.add_argument('--keys'); ap.add_argument('--shot', type=int, nargs='*', default=[]); ap.add_argument('--out', default='snes_shots')
ap.add_argument('--ram', nargs='*', default=[]); ap.add_argument('--trace', type=int, default=0)
ap.add_argument('--log', help='escape_log.json (+ escape_fc.json next to it): replayed by the game frame counter 0x5B6')
ap.add_argument('--gshot', type=int, nargs='*', default=[], help='screenshot when the replay reaches this log frame')
ap.add_argument('--vtrace', help='with --log: json {log frame: [ram16 of --ram addrs]} taken when each log frame starts')
ap.add_argument('--wdump', type=int, nargs='*', default=[], help='with --log: save the 128 KB WRAM when each of these log frames starts (wram_<j>.bin in --out)')
ap.add_argument('--wramdump', help='save the 128 KB WRAM at comma-separated video frames')
ap.add_argument('--vdump', nargs=2, metavar=('FRAMES', 'PREFIX'), help='save SNES PPU VRAM (memory id 3) after these video frames')
ap.add_argument('--pdump', nargs=2, metavar=('FRAMES', 'PREFIX'), help='save the decomp palette mirror (WRAM $0703, 512 bytes) after these video frames')
ap.add_argument('--fpsout', help='write (video frame, log frame) pairs to this file')
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)
keys_at = (lambda f: 0)
if a.keys:
    ns = {}; exec(open(a.keys).read(), ns); keys_at = ns['keys_at']
HERE = os.path.dirname(os.path.abspath(__file__))
core = Core(os.path.join(HERE, 'snes9x_libretro.dll'), os.path.abspath(a.rom))
IDS = ['B', 'Y', 'SELECT', 'START', 'UP', 'DOWN', 'LEFT', 'RIGHT', 'A', 'X', 'L', 'R']
BUTTONS.clear(); BUTTONS.update({n: i for i, n in enumerate(IDS)})
def wram16(addr):
    r = core.lib.retro_get_memory_data(2)
    return ctypes.cast(r + addr, ctypes.POINTER(ctypes.c_uint16))[0] if r else -1
import json
log = fc = None
if a.log:
    log = json.load(open(a.log)); fc = json.load(open(a.log.replace('escape_log', 'escape_fc')))
def poke16(addr, val):
    r = core.lib.retro_get_memory_data(2)
    if r: ctypes.cast(r + addr, ctypes.POINTER(ctypes.c_uint16))[0] = val
j = 0; last = None; done = set(); pairs = []; vt = {}
wramdump_frames = {int(value) for value in a.wramdump.split(',')} if a.wramdump else set()
for f in range(a.frames):
    if log is not None:
        cur = wram16(0x5b6)
        if cur != last and f > 0:
            for jj in range(j + 1, min(j + 400, len(fc))):
                if fc[jj] == cur: j = jj; break
            last = cur
            if a.vtrace: vt[j] = [wram16(int(x, 16)) for x in a.ram]
            if j in a.wdump:
                r = core.lib.retro_get_memory_data(2)
                open(os.path.join(a.out, 'wram_%d.bin' % j), 'wb').write(ctypes.string_at(r, 0x20000))
            for ad, vl in log[j][1]: poke16(ad, vl)
        k = log[j][0] if j < len(log) else 0
        pairs.append((f, j))
        for g in a.gshot:
            if j >= g and g not in done:
                done.add(g); w, h, rgb = core.rgb(); save_png(os.path.join(a.out, 'n%05d.png' % g), w, h, rgb); print('log frame', g, 'at video', f, flush=True)
        if j >= len(log) - 1: break
    else:
        k = keys_at(f)
    core.keys = {IDS[i] for i in range(12) if k & (1 << (15 - i))}
    core.run()
    if f in wramdump_frames:
        ptr = core.lib.retro_get_memory_data(2)
        size = core.lib.retro_get_memory_size(2)
        if not ptr or size != 0x20000:
            raise RuntimeError(f'Snes9x did not expose 128 KB of WRAM at frame {f} (size={size})')
        path = os.path.join(a.out, f'wram_video_{f}.bin')
        open(path, 'wb').write(ctypes.string_at(ptr, size))
        print('WRAM dump', size, 'bytes at video frame', f, '->', path, flush=True)
    if a.vdump:
        for frame in (int(value) for value in a.vdump[0].split(',')):
            if f == frame:
                ptr = core.lib.retro_get_memory_data(3)
                size = core.lib.retro_get_memory_size(3)
                if not ptr or size != 0x10000:
                    raise RuntimeError(f'Snes9x did not expose 64 KB of PPU VRAM at frame {f} (size={size})')
                path = '%s_%d.bin' % (a.vdump[1], f)
                open(path, 'wb').write(ctypes.string_at(ptr, size))
                print('VRAM dump', size, 'bytes at video frame', f, '->', path, flush=True)
    if a.pdump:
        for frame in (int(value) for value in a.pdump[0].split(',')):
            if f == frame:
                ptr = core.lib.retro_get_memory_data(2)
                size = core.lib.retro_get_memory_size(2)
                if not ptr or size < 0x0903:
                    raise RuntimeError(f'Snes9x did not expose WRAM palette mirror at frame {f} (size={size})')
                data = ctypes.string_at(ptr + 0x0703, 512)
                path = '%s_%d.bin' % (a.pdump[1], f)
                open(path, 'wb').write(data)
                print('palette mirror', len(data), 'bytes at video frame', f, '->', path, flush=True)
    if a.trace and f % a.trace == 0:
        print('video', f, ' '.join('%s=%04x' % (x, wram16(int(x, 16))) for x in a.ram), flush=True)
    if f in a.shot:
        w, h, rgb = core.rgb(); save_png(os.path.join(a.out, 's%05d.png' % f), w, h, rgb)
        print('shot', f, w, h, ' '.join('%s=%04x' % (x, wram16(int(x, 16))) for x in a.ram), flush=True)

if a.fpsout: json.dump(pairs, open(a.fpsout, 'w'))
if a.vtrace: json.dump(vt, open(a.vtrace, 'w'))

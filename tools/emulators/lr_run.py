"""Headless libretro frontend (Genesis Plus GX) for testing the Mega Drive ROM.

usage: python lr_run.py <rom> <frames> [--shot N ...] [--out dir] [--keys script.py]
  --shot N        save a PNG of video frame N
  --keys script   python file defining keys(frame)->set of button names (UP DOWN LEFT RIGHT A B C START X Y Z MODE)
Also reads the 68000 work RAM, so symbols of rom.out (nm) can be inspected with --sym name:size (printed at the end).
"""
import argparse
import ctypes
import os
import struct
import subprocess
import sys
import zlib
import json

HERE = os.path.dirname(os.path.abspath(__file__))

RETRO_ENVIRONMENT_GET_CAN_DUPE = 3
RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY = 9
RETRO_ENVIRONMENT_SET_PIXEL_FORMAT = 10
RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY = 31
RETRO_ENVIRONMENT_GET_LOG_INTERFACE = 27
RETRO_MEMORY_SYSTEM_RAM = 2
RETRO_MEMORY_VIDEO_RAM = 3

# libretro joypad ids -> Genesis Plus GX mapping (B=A? tested empirically, see BUTTONS)
ID = dict(B=0, Y=1, SELECT=2, START=3, UP=4, DOWN=5, LEFT=6, RIGHT=7, A=8, X=9, L=10, R=11)
# Genesis button -> libretro id used by Genesis Plus GX
BUTTONS = dict(A=ID['Y'], B=ID['B'], C=ID['A'], START=ID['START'], UP=ID['UP'], DOWN=ID['DOWN'], LEFT=ID['LEFT'],
               RIGHT=ID['RIGHT'], X=ID['L'], Y=ID['X'], Z=ID['R'], MODE=ID['SELECT'])


def save_png(path, w, h, rgb):
    raw = b''.join(b'\0' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


OPTS = {}                                 # core options (key -> value), set with --opt key=value


class Core:
    def __init__(self, dll, rom_path):
        self.lib = ctypes.CDLL(dll)
        self.fmt = 2                      # RGB565 default
        self.frame = None
        self.keys = set()
        self.frame_no = 0
        ENV = ctypes.CFUNCTYPE(ctypes.c_bool, ctypes.c_uint, ctypes.c_void_p)
        VID = ctypes.CFUNCTYPE(None, ctypes.c_void_p, ctypes.c_uint, ctypes.c_uint, ctypes.c_size_t)
        AUD = ctypes.CFUNCTYPE(None, ctypes.c_int16, ctypes.c_int16)
        AUDB = ctypes.CFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t)
        POLL = ctypes.CFUNCTYPE(None)
        INP = ctypes.CFUNCTYPE(ctypes.c_int16, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint)
        self._sysdir = ctypes.c_char_p(HERE.encode())
        self.vars_seen = set(); self.opts = dict(OPTS); self._optbuf = {}

        def env(cmd, data):
            if cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
                self.fmt = ctypes.cast(data, ctypes.POINTER(ctypes.c_uint)).contents.value
                return True
            if cmd in (RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY):
                ctypes.cast(data, ctypes.POINTER(ctypes.c_char_p))[0] = self._sysdir
                return True
            if cmd == 15:                      # GET_VARIABLE: {key, value}
                kv = ctypes.cast(data, ctypes.POINTER(ctypes.c_char_p))
                key = kv[0].decode()
                self.vars_seen.add(key)
                if key in self.opts:
                    self._optbuf[key] = ctypes.c_char_p(self.opts[key].encode())
                    kv[1] = self._optbuf[key]
                    return True
                return False
            if cmd == RETRO_ENVIRONMENT_GET_CAN_DUPE:
                ctypes.cast(data, ctypes.POINTER(ctypes.c_bool))[0] = True
                return True
            return False

        def video(data, w, h, pitch):
            if data:
                self.frame = (w, h, pitch, ctypes.string_at(data, pitch * h))

        def audio(l, r):
            pass

        def audio_batch(data, frames):
            return frames

        def poll():
            pass

        def inp(port, dev, idx, i):
            if port != 0 or dev != 1:
                return 0
            for name, lid in BUTTONS.items():
                if lid == i and name in self.keys:
                    return 1
            return 0

        self._cb = (ENV(env), VID(video), AUD(audio), AUDB(audio_batch), POLL(poll), INP(inp))
        lib = self.lib
        lib.retro_set_environment(self._cb[0])
        lib.retro_set_video_refresh(self._cb[1])
        lib.retro_set_audio_sample(self._cb[2])
        lib.retro_set_audio_sample_batch(self._cb[3])
        lib.retro_set_input_poll(self._cb[4])
        lib.retro_set_input_state(self._cb[5])
        lib.retro_init()

        class GameInfo(ctypes.Structure):
            _fields_ = [('path', ctypes.c_char_p), ('data', ctypes.c_void_p), ('size', ctypes.c_size_t), ('meta', ctypes.c_char_p)]
        rom = open(rom_path, 'rb').read()
        self._rom = ctypes.create_string_buffer(rom, len(rom))
        gi = GameInfo(rom_path.encode(), ctypes.cast(self._rom, ctypes.c_void_p), len(rom), None)
        if not lib.retro_load_game(ctypes.byref(gi)):
            raise SystemExit('retro_load_game failed')
        lib.retro_get_memory_data.restype = ctypes.c_void_p
        lib.retro_get_memory_size.restype = ctypes.c_size_t

    def set_pad(self, dev):
        self.lib.retro_set_controller_port_device(0, dev)

    def run(self):
        self.lib.retro_run()
        self.frame_no += 1

    def rgb(self):
        w, h, pitch, buf = self.frame
        out = bytearray(w * h * 3)
        if self.fmt == 1:                    # XRGB8888
            for y in range(h):
                row = buf[y * pitch:y * pitch + w * 4]
                out[y * w * 3:(y + 1) * w * 3:3] = row[2::4]
                out[y * w * 3 + 1:(y + 1) * w * 3:3] = row[1::4]
                out[y * w * 3 + 2:(y + 1) * w * 3:3] = row[0::4]
        else:                                # RGB565
            for y in range(h):
                for x in range(w):
                    v = buf[y * pitch + x * 2] | buf[y * pitch + x * 2 + 1] << 8
                    o = (y * w + x) * 3
                    out[o] = (v >> 11) * 255 // 31
                    out[o + 1] = ((v >> 5) & 63) * 255 // 63
                    out[o + 2] = (v & 31) * 255 // 31
        return w, h, bytes(out)

    def poke(self, off, v):
        p = self.lib.retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM)
        if not p:
            return
        ctypes.cast(p + (off ^ 1), ctypes.POINTER(ctypes.c_uint8))[0] = v

    def peek(self, off, n):
        p = self.lib.retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM)
        if not p:
            return bytes(n)
        return bytes(ctypes.cast(p + ((off + i) ^ 1), ctypes.POINTER(ctypes.c_uint8))[0] for i in range(n))

    def vram(self):
        # GPGX does not expose RETRO_MEMORY_VIDEO_RAM in this Windows build.
        # Do not infer VRAM offsets from save-state byte patterns: they can also
        # occur in CPU state/RAM and have produced false 64 KiB dumps.
        p = self.lib.retro_get_memory_data(RETRO_MEMORY_VIDEO_RAM)
        n = self.lib.retro_get_memory_size(RETRO_MEMORY_VIDEO_RAM)
        if not p or n != 0x10000:
            return b''
        return ctypes.string_at(p, n)

    def ram(self):
        p = self.lib.retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM)
        n = self.lib.retro_get_memory_size(RETRO_MEMORY_SYSTEM_RAM)
        return ctypes.string_at(p, n)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('rom')
    ap.add_argument('frames', type=int)
    ap.add_argument('--shot', type=int, nargs='*', default=[])
    ap.add_argument('--out', default=os.path.join(HERE, 'shots'))
    ap.add_argument('--keys')
    ap.add_argument('--sym', nargs='*', default=[])
    ap.add_argument('--symdump', nargs=3, metavar=('NAME', 'SIZE', 'PATH'), help='write bytes from a named 68000 RAM symbol to a binary file')
    ap.add_argument('--symshot', nargs=4, metavar=('FRAMES', 'NAME', 'SIZE', 'PREFIX'), help='dump a RAM symbol at selected video frames to PREFIX_FRAME.bin')
    ap.add_argument('--elf')
    ap.add_argument('--trace', type=int, default=0, help='print sm_frames every N video frames')
    ap.add_argument('--stackwm', action='store_true', help='print the stack watermark at the end (needs --elf)')
    ap.add_argument('--prof', action='store_true', help='with --trace: also print g_prof[8] (MD_PROF builds)')
    ap.add_argument('--log', help='input/poke log (smplay Game.save_log) replayed by game-frame counter')
    ap.add_argument('--gshot', type=int, nargs='*', default=[], help='save PNG when the game frame counter first reaches N')
    ap.add_argument('--ram', nargs='*', default=[], help='logical WRAM addresses (hex) printed at every --gshot')
    ap.add_argument('--dump', nargs=2, metavar=('FRAMES', 'PREFIX'), help='at each game frame in the comma list save the WRAM segments (json) to PREFIX_<frame>.json')
    ap.add_argument('--vdump', nargs=2, metavar=('FRAMES', 'PREFIX'), help='at each game frame in the comma list save the VDP VRAM (if the core exposes it) to PREFIX_<frame>.bin')
    ap.add_argument('--cram', help='with --shot: print CRAM and the sprite table at this VRAM address (hex), save VRAM')
    ap.add_argument('--snap', action='store_true', help='print the debug snapshot (DBG_SNAP builds): CRAM, first sprites, tile 0')
    ap.add_argument('--stopat', type=int, help='stop when the game frame counter reaches this value')
    ap.add_argument('--gdelay', type=int, default=0, help='take the --gshot pictures this many video frames later')
    ap.add_argument('--pad', type=lambda x: int(x, 0), help='libretro device for port 1 (GPGX: 0x101 = 3-button pad, 0x201 = 6-button pad)')
    ap.add_argument('--opt', nargs='*', default=[], help='core options key=value')
    ap.add_argument('--listvars', action='store_true')
    ap.add_argument('--stack', action='store_true', help='at the end dump return-address candidates of the 68000 stack (needs --elf)')
    ap.add_argument('--snes', help='python file with keys_at(game_frame) -> SNES pad bits; fed by the game frame counter (sm_frames)')
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    keys_fn = lambda f: set()
    if a.keys:
        ns = {}
        exec(open(a.keys).read(), ns)
        keys_fn = ns['keys']
    for kv in a.opt:
        k, v = kv.split('=', 1); OPTS[k] = v
    core = Core(os.path.join(HERE, 'genesis_plus_gx_libretro.dll'), a.rom)
    if a.pad is not None: core.set_pad(a.pad)
    smoff = None
    snes_fn = None
    if a.snes:
        ns2 = {}
        exec(open(a.snes).read(), ns2)
        snes_fn = ns2['keys_at']
    if (a.trace or a.snes or a.log) and a.elf:
        for l in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = l.split()
            if len(p) == 3 and p[2] == 'sm_frames':
                smoff = int(p[0], 16) & 0xffff
    log = json.load(open(a.log)) if a.log else None
    segs = {}
    if a.elf and (a.snes or a.log or a.dump):
        sys.path.insert(0, 'C:/proyectos/metroid_genesis/port/samus')
        from mmu_transform import SEGS
        symtab = {}
        for l in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = l.split()
            if len(p) == 3: symtab[p[2]] = int(p[0], 16)
        segs = [(n, a0, b0, symtab['ram_' + n] & 0xffff) for n, a0, b0, _ in SEGS]
    def poke16(addr, val):
        for n, a0, b0, base in segs:
            if a0 <= addr < b0:
                off = base + addr - a0
                core.poke(off, val & 0xff); core.poke(off + 1, (val >> 8) & 0xff)
                return
    def peek16(addr):
        for n, a0, b0, base in segs:
            if a0 <= addr < b0:
                off = base + addr - a0
                return core.peek(off, 1)[0] | core.peek(off + 1, 1)[0] << 8
        return -1
    done_g = set()
    symshot_frames = {int(x) for x in a.symshot[0].split(',')} if a.symshot else set()
    symshot_off = None
    if a.symshot and a.elf:
        for line in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = line.split()
            if len(p) == 3 and p[2] == a.symshot[1]:
                symshot_off = int(p[0], 16) & 0xffff
                break
        if symshot_off is None:
            raise SystemExit('symbol not found: ' + a.symshot[1])
    last_gf = [-1]
    logj, lastc = [0], [None]
    logfc = json.load(open(a.log.replace('escape_log', 'escape_fc'))) if a.log else None
    def game_frames():
        return int.from_bytes(core.peek(smoff, 4), 'big')
    # SNES pad bits -> Genesis buttons, as md_engine.c read_pad maps them back (6-button pad; menus use their own mapping)
    SNES2MD = [(0x1000, 'START'), (0x0080, 'C'), (0x8000, 'B'), (0x0040, 'A'), (0x0800, 'UP'), (0x0400, 'DOWN'), (0x0200, 'LEFT'), (0x0100, 'RIGHT'), (0x4000, 'X'), (0x2000, 'Y'), (0x0020, 'Z'), (0x0010, 'MODE')]
    SNES2MD_MENU = SNES2MD                       # (md_engine.c read_pad: one mapping everywhere)
    for f in range(a.frames):
        core.keys = keys_fn(f)
        if snes_fn is not None or log is not None:
            gf = game_frames()
            if log is not None:
                # the log is replayed by the game's own frame counter (nmi_frame_counter_word, 0x5B6) through escape_fc.json,
                # as snes_run.py does on the SNES: frames the game holds (lag, NMI waits) do not consume log entries
                cur = peek16(0x5B6)
                if cur != lastc[0] and f > 0:
                    for jj in range(logj[0] + 1, min(logj[0] + 400, len(logfc))):
                        if logfc[jj] == cur:
                            logj[0] = jj
                            break
                    lastc[0] = cur
                gf = logj[0]
                if gf < len(log):
                    if gf != last_gf[0]:
                        last_gf[0] = gf
                        for ad, vl in log[gf][1]: poke16(ad, vl)
                    k = log[gf][0]
                else:
                    k = 0
            else:
                k = snes_fn(gf)
            gstate = peek16(0x998) if segs else 99
            core.keys = {n for m, n in (SNES2MD_MENU if 0 <= gstate <= 5 else SNES2MD) if k & m}
            if a.vdump:
                for fr in [int(x) for x in a.vdump[0].split(',')]:
                    if gf >= fr and ('v', fr) not in done_g:
                        done_g.add(('v', fr))
                        v = core.vram()
                        if len(v) != 0x10000:
                            print('VRAM dump unavailable: this core does not expose RETRO_MEMORY_VIDEO_RAM', flush=True)
                        else:
                            open('%s_%d.bin' % (a.vdump[1], fr), 'wb').write(v)
                            print('vram dump', len(v), 'bytes at game frame', gf, flush=True)
            if a.dump:
                for fr in [int(x) for x in a.dump[0].split(',')]:
                    if gf >= fr and fr not in done_g:
                        done_g.add(fr)
                        out = {}
                        for n, a0, b0, base in segs:
                            out[n] = bytes(core.peek(base, b0 - a0)).hex()
                        json.dump({'frame': gf, 'seg': out}, open('%s_%d.json' % (a.dump[1], fr), 'w'))
                        print('dumped WRAM at game frame', gf, flush=True)
            if a.stopat is not None and gf >= a.stopat:
                break
            for gs in a.gshot:
                if gf >= gs and gs not in done_g:
                    if a.gdelay:
                        pend = getattr(main, 'pend', {}); main.pend = pend
                        pend.setdefault(gs, f + a.gdelay)
                        if f < pend[gs]: continue
                    done_g.add(gs)
                    w, h, rgb = core.rgb()
                    save_png(os.path.join(a.out, 'g%05d.png' % gs), w, h, rgb)
                    print('game frame', gs, 'saved (video', f, ')', ' '.join('%s=%04x' % (x, peek16(int(x, 16))) for x in a.ram), flush=True)
        core.run()
        if f in symshot_frames:
            size = int(a.symshot[2], 0)
            path = '%s_%d.bin' % (a.symshot[3], f)
            with open(path, 'wb') as out:
                out.write(core.peek(symshot_off, size))
            print('RAM symbol snapshot', a.symshot[1], size, 'bytes at video frame', f, '->', path, flush=True)
        if smoff is not None and a.trace and f % a.trace == 0:
            r = core.ram()
            b = [r[smoff ^ 1], r[(smoff + 1) ^ 1], r[(smoff + 2) ^ 1], r[(smoff + 3) ^ 1]]
            extra = ''
            if a.prof:
                if not hasattr(main, 'profoff'):
                    for l in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
                        p = l.split()
                        if len(p) == 3 and p[2] == 'g_prof': main.profoff = int(p[0], 16) & 0xffff
                pb = core.peek(main.profoff, 96)
                extra = ' prof ' + ' '.join(str(int.from_bytes(pb[4 * i:4 * i + 4], 'big')) for i in range(24))
            print('video', f, 'game frames', int.from_bytes(bytes(b), 'big'), extra, flush=True)
        if f in a.shot:
            w, h, rgb = core.rgb()
            save_png(os.path.join(a.out, 'f%05d.png' % f), w, h, rgb)
            print('frame', f, 'saved', w, 'x', h, flush=True)
            if a.cram:
                v = core.vram()
                n = core.lib.retro_serialize_size(); buf = ctypes.create_string_buffer(n); core.lib.retro_serialize(buf, n)
                c = buf.raw[core.vram_base + 0x10000:core.vram_base + 0x10080]
                print(' CRAM', ' '.join('%03x' % (c[2 * i] | c[2 * i + 1] << 8) for i in range(64)))
                sat = int(a.cram, 16)
                print(' SAT ', ' '.join('%04x' % (v[sat + 2 * i] << 8 | v[sat + 2 * i + 1]) for i in range(32)))
                open(os.path.join(a.out, 'v%05d.bin' % f), 'wb').write(v)
    if a.listvars:
        print('variables requested:', sorted(core.vars_seen))
    if a.snap:
        r = core.ram()
        g = lambda o: r[o ^ 1]
        w = lambda o: g(o) << 8 | g(o + 1)
        print('marker %04x' % w(0xFEFE))
        print('CRAM', ' '.join('%03x' % w(0xFE00 + 2 * i) for i in range(64)))
        print('SAT ', ' '.join('%04x' % w(0xFE80 + 2 * i) for i in range(32)))
        print('tile0', ' '.join('%04x' % w(0xFF00 + 2 * i) for i in range(16)))
    if a.stack:
        r = core.ram()
        g = lambda o: r[o ^ 1]
        L = lambda o: '%02x%02x%02x%02x' % tuple(g(o + i) for i in range(4))
        print('vector', '%02x%02x' % (g(0xFF04), g(0xFF05)), 'd0-d7', ' '.join(L(0xFF40 + 4 * i) for i in range(8)), 'a0-a6', ' '.join(L(0xFF60 + 4 * i) for i in range(7)))
        print('fault marker %02x%02x' % (g(0xFF0C), g(0xFF0D)), 'frame words', ' '.join('%02x%02x' % (g(o), g(o + 1)) for o in range(0xFF10, 0xFF30, 2)), 'sp', '%02x%02x%02x%02x' % tuple(g(o) for o in range(0xFF00, 0xFF04)))
    if a.stack and a.elf:
        import bisect
        syms = []
        for l in subprocess.run(['C:/sgdk/bin/nm.exe', '-n', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = l.split()
            if len(p) == 3 and p[1] in 'tTwW': syms.append((int(p[0], 16), p[2]))
        addrs = [x for x, _ in syms]
        r = core.ram()
        for off in range(0xFA00, 0xFE00, 2):
            v = (r[(off) ^ 1] << 24 | r[(off + 1) ^ 1] << 16 | r[(off + 2) ^ 1] << 8 | r[(off + 3) ^ 1]) if off + 3 < 0x10000 else 0
            if 0x200 <= v < 0x400000 and not v & 1:
                i = bisect.bisect_right(addrs, v) - 1
                print('%04x: %06x %s+%d' % (off, v, syms[i][1], v - syms[i][0]))
    if a.stackwm and a.elf:
        bend = None
        for l in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = l.split()
            if len(p) == 3 and p[2] == '_bend': bend = int(p[0], 16) & 0xffff
        r = core.peek(bend, 0xFE00 - bend)
        low = next((i for i, b in enumerate(r) if b != 0x5A), len(r))
        print('stack: free RAM %d bytes, never touched %d bytes (deepest use %d bytes)' % (len(r), low, 0xFE00 - bend - low))
        runs, i = [], 0
        while i < len(r):
            j = i
            while j < len(r) and (r[j] == 0x5A) == (r[i] == 0x5A): j += 1
            runs.append(('5A' if r[i] == 0x5A else 'used', '%04x' % (bend + i), j - i)); i = j
        print('  ', runs[:20])
    if a.sym and a.elf:
        sym = {}
        for l in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = l.split()
            if len(p) == 3:
                sym[p[2]] = int(p[0], 16)
        ram = core.ram()
        for s in a.sym:
            name, n = (s.split(':') + ['4'])[:2]
            off = sym[name] & 0xffff
            print(name, core.peek(off, int(n)).hex())
    if a.symdump and a.elf:
        name, size, path = a.symdump
        sym = {}
        for line in subprocess.run([os.environ.get('GDK', 'C:/sgdk') + '/bin/nm.exe', a.elf], capture_output=True, text=True).stdout.splitlines():
            p = line.split()
            if len(p) == 3:
                sym[p[2]] = int(p[0], 16)
        if name not in sym:
            raise SystemExit('symbol not found: ' + name)
        data = core.peek(sym[name] & 0xffff, int(size, 0))
        with open(path, 'wb') as f:
            f.write(data)
        print('RAM symbol dump', name, len(data), 'bytes ->', path)


if __name__ == '__main__':
    main()

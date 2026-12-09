"""Ventana para jugar la ROM con el núcleo Genesis Plus GX de las pruebas (sin sonido).

Uso, desde genesis/: python tools/emulators/play.py [out/rom.bin] [--scale 3]

Teclas: flechas = cruceta, Z = A (agarrar, correr y disparar), X = B (saltar), C = C (salto con giro),
        Enter = START (pausa; con abajo suelta el objeto de la caja), S = MODE (también lo suelta;
        Back en el mando XInput), F1 = reiniciar, P = pausa de la ventana, Esc = salir.
Mando XInput: A = saltar (B), X/Y = correr (A), B = giro (C), Start = START.
Mando: XInput (Xbox y compatibles) o cualquier mando USB por winmm. En la ventana se ven los números
de los botones pulsados; para cambiar el reparto: --pad "B=0,A=2,C=1,START=9" (botón Genesis=número).
"""
import ctypes
import argparse
import os
import sys
import time
import tkinter as tk

import numpy as np
from PIL import Image, ImageTk

HERE = os.path.dirname(os.path.abspath(__file__))
# Reutiliza la clase Core de lr_run.py (todo lo anterior a main)
exec(open(os.path.join(HERE, 'lr_run.py'), encoding='utf-8').read().split('def main():')[0])

KEYMAP = {
    'Up': 'UP', 'Down': 'DOWN', 'Left': 'LEFT', 'Right': 'RIGHT',
    'z': 'A', 'x': 'B', 'c': 'C', 'Return': 'START', 's': 'MODE',
}


class Pad:
    """Lee el primer mando: XInput si hay uno, si no winmm (joyGetPosEx)."""
    XI = {0x0001: 'UP', 0x0002: 'DOWN', 0x0004: 'LEFT', 0x0008: 'RIGHT', 0x0010: 'START',
          0x1000: 'B', 0x4000: 'A', 0x8000: 'A', 0x2000: 'C', 0x0020: 'MODE'}  # Back = MODE  # A abajo=saltar, X/Y=correr, B=giro

    class XState(ctypes.Structure):
        _fields_ = [('packet', ctypes.c_uint32), ('buttons', ctypes.c_uint16), ('lt', ctypes.c_uint8),
                    ('rt', ctypes.c_uint8), ('lx', ctypes.c_int16), ('ly', ctypes.c_int16),
                    ('rx', ctypes.c_int16), ('ry', ctypes.c_int16)]

    class JoyInfoEx(ctypes.Structure):
        _fields_ = [(n, ctypes.c_uint32) for n in ('size', 'flags', 'x', 'y', 'z', 'r', 'u', 'v', 'buttons',
                                                   'button_number', 'pov', 'res1', 'res2')]

    def __init__(self, mapping):
        self.map = mapping
        self.xi = None
        for name in ('xinput1_4', 'xinput1_3', 'xinput9_1_0'):
            try:
                self.xi = getattr(ctypes.windll, name)
                break
            except OSError:
                pass
        try:
            self.winmm = ctypes.windll.winmm
        except OSError:
            self.winmm = None
        self.info = ''

    def read(self):
        keys = set()
        if self.xi:
            st = self.XState()
            for i in range(4):
                if self.xi.XInputGetState(i, ctypes.byref(st)) == 0:
                    for bit, name in self.XI.items():
                        if st.buttons & bit:
                            keys.add(name)
                    if st.lx < -12000: keys.add('LEFT')
                    if st.lx > 12000: keys.add('RIGHT')
                    if st.ly > 12000: keys.add('UP')
                    if st.ly < -12000: keys.add('DOWN')
                    self.info = 'Mando Xbox %d' % i
                    return keys
        if self.winmm:
            ji = self.JoyInfoEx()
            ji.size = ctypes.sizeof(ji)
            ji.flags = 0xFF  # JOY_RETURNALL
            for j in range(16):
                if self.winmm.joyGetPosEx(j, ctypes.byref(ji)) == 0:
                    if ji.x < 16384: keys.add('LEFT')
                    if ji.x > 49151: keys.add('RIGHT')
                    if ji.y < 16384: keys.add('UP')
                    if ji.y > 49151: keys.add('DOWN')
                    if ji.pov != 0xFFFF and ji.pov <= 36000:
                        d = ji.pov
                        if d >= 31500 or d <= 4500: keys.add('UP')
                        if 4500 <= d <= 13500: keys.add('RIGHT')
                        if 13500 <= d <= 22500: keys.add('DOWN')
                        if 22500 <= d <= 31500: keys.add('LEFT')
                    pressed = [b for b in range(32) if ji.buttons & (1 << b)]
                    for b in pressed:
                        for name, num in self.map.items():
                            if num == b:
                                keys.add(name)
                    self.info = 'Mando USB %d, botones pulsados: %s' % (j, pressed or '-')
                    return keys
        self.info = 'Sin mando detectado'
        return keys


def frame_image(core):
    w, h, pitch, buf = core.frame
    if core.fmt == 1:  # XRGB8888
        a = np.frombuffer(buf, np.uint8).reshape(h, pitch // 4, 4)[:, :w]
        rgb = a[:, :, 2::-1]
    else:  # RGB565
        a = np.frombuffer(buf, np.uint16).reshape(h, pitch // 2)[:, :w].astype(np.uint32)
        rgb = np.stack(((a >> 11) * 255 // 31, ((a >> 5) & 63) * 255 // 63, (a & 31) * 255 // 31), -1)
    return Image.fromarray(np.ascontiguousarray(rgb, dtype=np.uint8), 'RGB')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('rom', nargs='?', default=os.path.join(HERE, '..', '..', 'out', 'rom.bin'))
    ap.add_argument('--scale', type=int, default=3)
    ap.add_argument('--pad', default='B=0,A=2,C=1,START=9',
                    help='mando USB (winmm): boton Genesis = numero de boton, p.ej. "B=0,A=2,C=1,START=9"')
    a = ap.parse_args()
    rom = os.path.abspath(a.rom)

    state = {'core': Core(os.path.join(HERE, 'genesis_plus_gx_libretro.dll'), rom), 'pause': False}
    state['core'].set_pad(0x201)  # mando de 6 botones: MODE suelta el objeto de la caja de reserva
    held = set()
    pad = Pad({k.strip().upper(): int(v) for k, v in (x.split('=') for x in a.pad.split(','))})

    root = tk.Tk()
    root.title('Mega Mario World - ' + os.path.basename(rom))
    label = tk.Label(root, bg='black')
    label.pack()
    tk.Label(root, text='Flechas  Z=A giro  X=B correr  C=saltar  S=MODE caja  Enter=START  F1=reiniciar  P=pausa  Esc=salir').pack()
    status = tk.Label(root, text='')
    status.pack()

    def down(e):
        k = e.keysym if e.keysym in KEYMAP else e.keysym.lower()
        if k in KEYMAP:
            held.add(KEYMAP[k])
        elif e.keysym == 'Escape':
            root.destroy()
        elif e.keysym == 'F1':
            state['core'].lib.retro_reset()
        elif k == 'p':
            state['pause'] = not state['pause']

    def up(e):
        k = e.keysym if e.keysym in KEYMAP else e.keysym.lower()
        if k in KEYMAP:
            held.discard(KEYMAP[k])

    root.bind('<KeyPress>', down)
    root.bind('<KeyRelease>', up)

    period = 1.0 / 60
    nxt = [time.perf_counter()]

    def tick():
        core = state['core']
        if not state['pause']:
            core.keys = set(held) | pad.read()
            if core.frame_no % 10 == 0:
                status.configure(text=pad.info + ('   (sin sonido: la ROM aún no tiene música)'))
            core.run()
            if core.frame:
                img = frame_image(core)
                img = img.resize((img.width * a.scale, img.height * a.scale), Image.NEAREST)
                photo = ImageTk.PhotoImage(img)
                label.configure(image=photo)
                label.image = photo
        nxt[0] += period
        delay = nxt[0] - time.perf_counter()
        if delay < -0.1:  # va atrasado: no intentar recuperar
            nxt[0] = time.perf_counter()
            delay = 0
        root.after(max(1, int(delay * 1000)), tick)

    root.after(1, tick)
    root.mainloop()


if __name__ == '__main__':
    main()

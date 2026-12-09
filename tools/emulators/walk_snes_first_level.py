def keys_at(frame):
    if frame in (260, 720):
        return 0x1000
    if frame in (900, 1100, 1300, 1500, 1700, 1900, 2100, 2300):
        return 0x0080
    if 2700 <= frame < 2900:
        return 0x0100
    if 3150 <= frame < 3210:
        return 0x0200
    if frame == 3350:
        return 0x0080
    if 3600 <= frame < 4000:
        return 0x4100  # Right + Y (run) on SNES controller.
    return 0

"""Capture the four 8 KiB windows holding the level's Genesis tile patterns."""


def keys(frame):
    if 110 <= frame < 125:
        return {'A', 'START'}
    if 130 <= frame < 145:
        return {'B', 'START'}
    if 150 <= frame < 165:
        return {'C', 'START'}
    if 170 <= frame < 185:
        return {'X', 'START'}
    return set()

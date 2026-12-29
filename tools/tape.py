"""The memory of the original after its tape has loaded, from 0x4000 on.

The tape's long block has 48896 bytes. Each is XORed with 0x79 and with a byte
of the memory 763 places back: first of the ROM's font, from 0x3D05, then of
what is loaded already. Then two halves of 0x8200 to 0xFDFF change places, the
second one backwards. docs/map.md has the details.

The ROM is that of a 48K Spectrum: 16384 bytes, or a longer file that ends with
it. SPECTRUM_ROM in the shell has its path.
"""
import os
import sys

START = 1016
LENGTH = 0xBF00
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def rom():
    path = os.environ.get('SPECTRUM_ROM')
    if not path:
        sys.exit('set SPECTRUM_ROM to the ROM of a 48K Spectrum')
    with open(path, 'rb') as f:
        return f.read()[-16384:]


def memory(tape=None, font=None):
    """49152 bytes: address a is at a - 0x4000."""
    if tape is None:
        with open(os.path.join(HERE, 'original', 'Space Harrier.tzx'), 'rb') as f:
            tape = f.read()
    m = bytearray(rom()) + bytearray(0xC000) if font is None else bytearray(0x3D00) + font + bytearray(0xC000)
    for i, x in enumerate(tape[START:START + LENGTH]):
        m[0x4000 + i] = x ^ 0x79 ^ m[0x3D05 + i]
    for i in range(0x357F):
        a, b = 0x8200 + i, 0xFDFF - i
        m[a], m[b] = m[b], m[a]
    return bytes(m[0x4000:])

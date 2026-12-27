# mkrom.py OUT TRACK : 512KB Mega Drive ROM that enables the MD+ overlay (0xCD54 to 0x3F7FA) and sends
# command 0x12nn (play track nn, looped) to 0x3F7FE, then loops forever.
import struct, sys
rom = bytearray(0x80000)
struct.pack_into('>II', rom, 0, 0x00FFFFF0, 0x200)
for i in range(2, 64): struct.pack_into('>I', rom, i*4, 0x200)
rom[0x100:0x120] = b'SEGA MEGA DRIVE (C)TEST 2026.DEC'
name = b'MDPLUS AUDIO TEST'.ljust(48, b' '); rom[0x120:0x150] = name; rom[0x150:0x180] = name
rom[0x180:0x18e] = b'GM 00000000-00'
struct.pack_into('>IIII', rom, 0x1a0, 0, len(rom)-1, 0xff0000, 0xffffff)
rom[0x1f0:0x1f3] = b'JUE'
code = bytes.fromhex('46FC2700' '33FCCD540003F7FA' '33FC12%02X0003F7FE' % int(sys.argv[2]) + '60FE')
rom[0x200:0x200+len(code)] = code
open(sys.argv[1], 'wb').write(rom)

from struct import pack_into
from release_pe import EXPORTS, PROGRAMS

def image(name, exports=None):
    """a minimal x64 image of the kind release_pe expects for name: a DLL with its exports, or a console program
    (PROGRAMS) without exports. exports= forces an export table (to test rejection)."""
    program = name in PROGRAMS
    names = sorted(EXPORTS[name] if exports is None else exports)
    data = bytearray(0x1000)
    def put(at, value, fmt="I"):
        pack_into("<"+fmt, data, at, value)
    data[:2] = b"MZ"
    put(60, 64)
    data[64:70] = b"PE\0\0d\x86"
    put(70, 1, "H")
    put(84, 240, "H")
    put(86, 0x0022 if program else 0x2022, "H")
    put(88, 0x20b, "H")
    if program:
        put(88+68, 3, "H")  # console subsystem
    put(196, 16)
    for i, v in enumerate((512 if names else 0, 1024 if names else 0, 1536, 40)):
        put(200+i*4, v)
    for i, v in enumerate((512, 3584, 512)):
        put(340+i*4, v)
    put(364, 0x20000000)
    if names:
        for i, v in enumerate((len(names), len(names), 600, 700, 800)):
            put(532+i*4, v)
    pos = 850
    for i, symbol in enumerate(names):
        put(600+i*4, 2048+i)
        put(700+i*4, pos)
        put(800+i*2, i, "H")
        data[pos:pos+len(symbol)] = symbol.encode()
        pos += len(symbol)+1
    put(1548, 1700)
    data[1700:1712] = b"kernel32.dll"
    put(1552, 1800)
    return bytes(data)

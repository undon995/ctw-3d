"""Makes a 3D street-view version of YOUR OWN copy of GTA: Chinatown Wars (PSP, US version, ULUS10490).

    python build.py "my game.iso"

Your ISO is only read, never changed. See README.md."""
import hashlib, json, os, shutil, struct, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); WORK = os.path.join(HERE, 'work')
sys.path.insert(0, os.path.join(HERE, 'tools'))
import people, poses, skins

SHEETS = {203: 0xeb800, 204: 0x10c000, 205: 0x12c800, 206: 0x14d000, 207: 0x16d800, 208: 0x18e000}   # places inside GAME.PAK
FRAMES, FRAMES_SIZE = 0xdc000, 0xf754
ELF_SHA256 = 'f873499426d72dcd1ada1e54ec4528d0912a707330f9994de13293028edef9c9'                                    # the US game program, decrypted
ELF_SIZE = 3692160
EBOOT, PAK = '/PSP_GAME/SYSDIR/EBOOT.BIN', '/PSP_GAME/USRDIR/WAD/GAME.PAK'

def files(f):
    """every file in the ISO: path -> (offset, size, offset of its directory record)"""
    out = {}
    def walk(lba, size, path):
        f.seek(lba * 2048); d = f.read(size); i = 0
        while i < len(d):
            n = d[i]
            if not n: i = (i // 2048 + 1) * 2048; continue
            l, s = struct.unpack_from('<I', d, i + 2)[0], struct.unpack_from('<I', d, i + 10)[0]
            name = d[i + 33:i + 33 + d[i + 32]]
            if name not in (b'\0', b'\1'):
                p = path + '/' + name.decode('latin1').split(';')[0]
                if d[i + 25] & 2: walk(l, s, p)
                else: out[p] = (l * 2048, s, lba * 2048 + i)
            i += n
    f.seek(0x8000); v = f.read(2048)
    if v[1:6] != b'CD001': sys.exit('This is not a plain .iso file (a .cso has to be unpacked first).')
    walk(struct.unpack_from('<I', v, 158)[0], struct.unpack_from('<I', v, 166)[0], '')
    return out

def program(f, L):
    """the decrypted game program"""
    def good(p):                                                      # PPSSPP's dump has a few extra bytes at the end
        if not os.path.isfile(p) or os.path.getsize(p) > 1 << 23: return None
        d = open(p, 'rb').read()[:ELF_SIZE]; return d if hashlib.sha256(d).hexdigest() == ELF_SHA256 else None
    os.makedirs(WORK, exist_ok=True)
    for d in (WORK, HERE):
        for n in sorted(os.listdir(d)):
            if good(os.path.join(d, n)): return good(os.path.join(d, n))
    enc = os.path.join(WORK, 'EBOOT.BIN'); dec = os.path.join(WORK, 'game.elf')
    f.seek(L[EBOOT][0]); open(enc, 'wb').write(f.read(L[EBOOT][1]))
    tool = shutil.which('pspdecrypt') or next((p for p in (os.path.join(HERE, n) for n in ('pspdecrypt', 'pspdecrypt.exe')) if os.path.isfile(p)), None)
    if tool:
        subprocess.run([tool, enc, '-o', dec])
        if good(dec): return good(dec)
        sys.exit('pspdecrypt did not give the expected program. Only the original US version (ULUS10490) works.')
    sys.exit('One step left: the game program is encrypted and has to be decrypted once.\n'
             'I saved it as  %s\nDecrypt it (with PPSSPP or pspdecrypt), put the result in the "work" folder and run this again.\nREADME.md shows how.' % enc)

def hook(pak):
    """our code, with the skins and poses made from the user's own game filled in"""
    sheets = {t: pak[o:o + 16 + 0x20000] for t, o in SHEETS.items()}
    if any(b[4:6] != b'\x09\x09' for b in sheets.values()): sys.exit('Pictures not found: only the original US version (ULUS10490) works.')
    people.load(sheets, pak[FRAMES:FRAMES + FRAMES_SIZE])
    h = bytearray(open(os.path.join(HERE, 'data', 'hook.bin'), 'rb').read())
    at = {k: int(v, 16) for k, v in json.load(open(os.path.join(HERE, 'data', 'hook.json'))).items()}
    index, data = poses.make(); skin = skins.make()
    assert len(skin) == 0x1020 and len(index) == 0x450 and len(data) == 23358
    for k, b in (('skin', skin), ('pose_index', index), ('pose_data', data)): h[at[k] - CODE:at[k] - CODE + len(b)] = b
    return bytes(h), at

T0, O0, CODE, ROOM = 0x08804040, 0x1018, 0x08DA3C00, 0xE000
def patch(elf, h, at):
    b = bytearray(elf); o = lambda a: a - T0 + O0
    get = lambda a: struct.unpack_from('<I', b, o(a))[0]
    def put(a, old, new): assert get(a) == old, 'different game version'; struct.pack_into('<I', b, o(a), new)
    jump = lambda op, a: op << 26 | (a >> 2 & 0x3FFFFFF)
    put(0x088559AC, 0x27BDFE50, jump(2, CODE)); put(0x088559B0, 0xAFB00194, 0)                          # camera
    for vt, fn in ((0x8B74A50, 0x88CA5C4), (0x8B749D8, 0x88C91C0), (0x8B74AC8, 0x88CD17C), (0x8B7E00C, 0x89AF35C)): put(vt + 68, fn, at['process'])
    put(0x89B1F8C, jump(3, 0x89B1AFC), jump(3, at['tilt_site'])); put(0x89B2770, jump(3, 0x89E1824), jump(3, at['finish']))   # people
    put(0x8A617D8, jump(3, 0x89E06E4), jump(3, at['visible'])); put(0x8A61D50, jump(3, 0x8A616FC), jump(3, at['cuts']))       # water and see-through pieces
    put(0x8A61D68, jump(3, 0x89E0720), jump(3, at['cutter'])); put(0x8A61C40, 0x12C00005, 0x12C00035)
    put(0x8921C34, jump(3, 0x8B35374), jump(3, at['pads']))                                                                       # buttons: the D-pad looks around
    put(0x88D2318, jump(3, 0x8A8DF20), jump(3, at['haze']))                                                                       # no white fog at night
    t, off, va, pa, fs, ms, fl, al = struct.unpack_from('<8I', b, 84)
    assert (off, va, fs, ms) == (0x385000, 0x08BC7FA0, 0x110, 0x1DBC28) and len(h) <= ROOM
    new = bytearray(CODE + ROOM - va); new[:fs] = b[off:off + fs]; new[CODE - va:CODE - va + len(h)] = h
    at_file = (len(b) + 0xFFF) & ~0xFFF; b += bytes(at_file - len(b)) + new
    struct.pack_into('<8I', b, 84, t, at_file, va, pa, len(new), len(new), fl, al)
    return bytes(b)

def write_iso(src, dst, new, rec):
    both = lambda v: struct.pack('<I', v) + struct.pack('>I', v)
    tmp = dst + '.part'; shutil.copyfile(src, tmp)
    with open(tmp, 'r+b') as f:
        f.seek(0, 2); end = f.tell()
        if end % 2048: f.write(bytes(-end % 2048)); end = f.tell()
        f.write(new + bytes(-len(new) % 2048)); total = f.tell() // 2048
        f.seek(rec + 2); f.write(both(end // 2048) + both(len(new)))
        f.seek(0x8000 + 80); f.write(both(total))
    with open(tmp, 'rb') as f:
        o, s, _ = files(f)[EBOOT]; f.seek(o)
        if f.read(s) != new: sys.exit('The new ISO did not read back correctly. Is the disk full?')
    os.replace(tmp, dst)

def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    src = sys.argv[1]; dst = os.path.join(os.path.dirname(os.path.abspath(src)), 'CTW 3D.iso')
    if not os.path.isfile(src): sys.exit('File not found: ' + src)
    if os.path.exists(dst): sys.exit('"%s" already exists. Move or delete it first.' % dst)
    with open(src, 'rb') as f:
        L = files(f)
        if EBOOT not in L or PAK not in L: sys.exit('This is not GTA: Chinatown Wars for PSP.')
        elf = program(f, L); f.seek(L[PAK][0]); pak = f.read(0x240000)
    print('Making the 3D people from your game pictures...'); h, at = hook(pak)
    print('Writing the new ISO...'); write_iso(src, dst, patch(elf, h, at), L[EBOOT][2])
    print('Done: ' + dst)

if __name__ == '__main__': main()

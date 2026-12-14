"""Check mmbn-regen decode-list against Capstone (needs the venv python with capstone).

    MMBN_REGEN=path/to/mmbn-regen python tests/cmp_capstone.py thumb      # all 65536 halfwords + BL pairs
    MMBN_REGEN=... python tests/cmp_capstone.py arm 400000                # random ARM words (unsupported ones are skipped)
"""
import struct, subprocess, sys, random
from capstone import *
import os
RG = os.environ.get('MMBN_REGEN', 'tools/rust/target/release/mmbn-regen')
mdT = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
mdA = Cs(CS_ARCH_ARM, CS_MODE_ARM)
ADDR = 0x08001000

def cap(md, b, thumb):
    i = next(md.disasm(b, ADDR), None)
    if i is None: return 'NONE'
    if thumb and i.size == 4 and i.mnemonic != 'bl': return 'NONE'
    return f"{i.size} {i.mnemonic}|{i.op_str}"

def run(inputs):
    open('/tmp/mmbn-regen-in.txt', 'w').write('\n'.join(inputs) + '\n')
    out = subprocess.run([RG, 'decode-list', '/tmp/mmbn-regen-in.txt'], capture_output=True, text=True).stdout.split('\n')
    return out

def compare(name, inputs, bytesf, md, thumb):
    out = run(inputs)
    bad = 0
    for k, line in enumerate(inputs):
        b = bytesf(line)
        exp = cap(md, b, thumb)
        if exp != out[k]:
            bad += 1
            if bad <= 15: print(name, line, 'cap=', exp, 'rust=', out[k])
    print(name, len(inputs), 'mismatches', bad)

def hb(line): return bytes.fromhex(line.split()[1])

mode = sys.argv[1]
if mode == 'thumb':
    ins = ['t ' + struct.pack('<HH', hw, 0).hex() for hw in range(65536)]
    compare('thumb16', ins, hb, mdT, True)
    random.seed(1)
    ins = []
    for hw1 in [0xF000, 0xF001, 0xF3FF, 0xF400, 0xF7FF, 0xF5A5, 0xF2C3, 0xF6D1, 0xF123, 0xF7C0, 0xF040, 0xF3C0, 0xF7FE, 0xF420, 0xF500, 0xF63F]:
        for hw2 in range(0, 65536, 3):
            ins.append('t ' + struct.pack('<HH', hw1, hw2).hex())
    compare('thumbBL', ins, hb, mdT, True)
else:
    random.seed(2)
    ins = []
    for _ in range(int(sys.argv[2])):
        w = random.getrandbits(32)
        if random.random() < 0.7: w = (w & 0x0FFFFFFF) | (random.choice([0xE, 0xE, 0xE, 0x0, 0x1, 0x3, 0x9, 0xA]) << 28)
        ins.append('a ' + struct.pack('<I', w).hex())
    out = run(ins)
    bad = 0; err = 0; cnt = {}
    for k, line in enumerate(ins):
        exp = cap(mdA, hb(line), False)
        if out[k] == 'ERR': err += 1; continue
        if exp != out[k]:
            bad += 1
            w = struct.unpack('<I', hb(line))[0]
            if bad <= 40: print(f"{w:08x} cap=", exp, 'rust=', out[k])
    print('arm', len(ins), 'mismatches', bad, 'unsupported', err)

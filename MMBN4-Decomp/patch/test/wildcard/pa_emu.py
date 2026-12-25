"""Run BN4_PA_CHECK_ROW (0x0801F46A) from a ROM in unicorn over every 3-code hand and compare
with the models in pa_model.py. Usage (WSL venv with unicorn): pa_emu.py <rom> old|new;
old = an original ROM, new = a build (build/bn4_*_overhaul.gba)."""
import sys, itertools, struct
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import *
sys.path.insert(0, sys.path[0]); from pa_model import orig, new, S
rom, which = open(sys.argv[1], "rb").read(), sys.argv[2]
model = orig if which == "old" else new
mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
mu.mem_map(0x08000000, 0x01000000); mu.mem_write(0x08000000, rom)
mu.mem_map(0x02000000, 0x00040000); mu.mem_map(0x03000000, 0x8000); mu.mem_map(0x0E000000, 0x1000)
HAND, RECIPE, RET, CHIP = 0x02033000, 0x02030000, 0x0E000000, 0x2A
mu.mem_write(RECIPE, bytes([3, 0]) + struct.pack("<HH", 0x123, CHIP))
def call(ids, codes):
    mu.mem_write(HAND, struct.pack("<3H", *ids)); mu.mem_write(HAND + 0x30, struct.pack("<3H", *codes))
    regs = {UC_ARM_REG_R3: RECIPE, UC_ARM_REG_R4: HAND, UC_ARM_REG_R5: 0x55, UC_ARM_REG_R6: 0x66,
            UC_ARM_REG_R7: 0x77, UC_ARM_REG_SP: 0x03007F00, UC_ARM_REG_LR: RET | 1}
    for r, v in regs.items(): mu.reg_write(r, v)
    mu.emu_start(0x0801F46A | 1, RET, count=2000)
    for r in (UC_ARM_REG_R3, UC_ARM_REG_R4, UC_ARM_REG_R5, UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_SP):
        assert mu.reg_read(r) == regs[r], f"register {r} not kept"
    return mu.reg_read(UC_ARM_REG_R0)
codes = list(range(26)) + [S]; mism = 0; acc = 0
for t in itertools.product(codes, repeat=3):
    r = call((CHIP,) * 3, t); acc += r == 1
    if (r == 1) != model(t): mism += 1
idfail = sum(call(ids, (0, 1, 2)) for ids in ((CHIP, CHIP, 1), (1, CHIP, CHIP), (CHIP, 7, CHIP)))
print(f"{which}: {acc} of {27**3} hands accepted, {mism} differ from the model, wrong-chip hands accepted: {idfail}")
sys.exit(1 if mism or idfail else 0)

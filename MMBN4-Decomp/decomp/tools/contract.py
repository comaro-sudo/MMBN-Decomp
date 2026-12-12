#!/usr/bin/env python3
"""Infer Thumb register & CPSR flag contracts from decomp/asm/*.s (Phase C-0).

Usage:
    python3 tools/contract.py SeedRNG GetRNG WorldToScreen_Ortho
    python3 tools/contract.py 0x08003728

Reads decomp/symbols/names.txt and decomp/asm/*.s (read-only) and reports for
each target function:
  - RS/BM address & defining asm file
  - Preserved registers (from entry push / exit pop)
  - Approximate input registers (r0..r7 read before written, plus sl/r10)
  - Callees (bl targets)
  - Callers that branch immediately on CPSR flags after `bl <func>`
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

DECOMP_DIR = Path(__file__).resolve().parents[1]
ASM_DIR = DECOMP_DIR / "asm"
NAMES_FILE = DECOMP_DIR / "symbols" / "names.txt"

LOW_REGS = [f"r{i}" for i in range(8)]
REG_RE = re.compile(r"\b(r[0-7]|r10|sl|lr|pc)\b")
COND_BRANCH_RE = re.compile(r"^\s*b(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)\b")
FLAG_CLOBBER_RE = re.compile(
    r"^\s*(cmp|cmn|tst|adds|subs|ands|orrs|eors|bics|lsls|lsrs|asrs|rors|mvns|rsbs|muls|movs)\b"
)


def load_names() -> tuple[dict[str, str], dict[str, str]]:
    """Return (name->rs_addr_hex8, rs_addr_hex8->name)."""
    name_to_addr: dict[str, str] = {}
    addr_to_name: dict[str, str] = {}
    if not NAMES_FILE.exists():
        return name_to_addr, addr_to_name
    for line in NAMES_FILE.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        if len(parts) >= 5 and re.fullmatch(r"[0-9A-Fa-f]{8}", parts[0]):
            addr = parts[0].upper()
            sym = parts[4]
            name_to_addr[sym] = addr
            addr_to_name.setdefault(addr, sym)
    return name_to_addr, addr_to_name


def find_function_body(label: str) -> tuple[Path | None, list[str]]:
    pat = re.compile(rf"^{re.escape(label)}:")
    for path in sorted(ASM_DIR.glob("*.s")):
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        for i, line in enumerate(lines):
            if pat.match(line):
                body = [line]
                for j in range(i + 1, min(len(lines), i + 250)):
                    nxt = lines[j]
                    if nxt.startswith("    .global ") or nxt.startswith(".global "):
                        break
                    body.append(nxt)
                return path, body
    return None, []


def analyze_body(body: list[str]) -> dict[str, object]:
    pushed: set[str] = set()
    written: set[str] = set()
    inputs: list[str] = []
    uses_sl = False
    callees: list[str] = []

    for raw in body[1:]:
        code = raw.split("@", 1)[0].strip()
        if not code or code.startswith(".") or code.endswith(":"):
            continue
        parts = code.split(None, 1)
        mnem = parts[0].lower()
        ops = parts[1] if len(parts) > 1 else ""

        if mnem == "push":
            for r in REG_RE.findall(ops):
                pushed.add(r)
            continue
        if mnem == "pop":
            continue
        if mnem == "bl":
            target = ops.split()[0]
            if target not in callees:
                callees.append(target)
            # AAPCS / Thumb calls may clobber r0-r3
            for r in ("r0", "r1", "r2", "r3"):
                written.add(r)
            continue

        if "sl" in REG_RE.findall(ops) or "r10" in REG_RE.findall(ops):
            uses_sl = True

        # Split operands to separate destination (first operand for most ALU/ldr)
        op_list = [o.strip() for o in ops.split(",")] if ops else []
        reads: list[str] = []
        writes: list[str] = []

        if mnem.startswith("str"):
            reads = REG_RE.findall(ops)
        elif mnem in ("cmp", "cmn", "tst", "bx"):
            reads = REG_RE.findall(ops)
        elif mnem in ("stm", "stmia"):
            reads = REG_RE.findall(ops)
        elif mnem in ("ldm", "ldmia"):
            if op_list:
                reads = REG_RE.findall(op_list[0])
                writes = REG_RE.findall(",".join(op_list[1:]))
        elif len(op_list) >= 2:
            # 2-op Thumb ALU (adds r0, r1 / orrs r0, r1) reads dst too unless mov/ldr/mvn/neg/rsb
            dst_regs = REG_RE.findall(op_list[0])
            src_regs = REG_RE.findall(",".join(op_list[1:]))
            writes = dst_regs
            if mnem in ("mov", "movs", "ldr", "ldrb", "ldrh", "ldrsb", "ldrsh", "mvns"):
                reads = src_regs
            elif len(op_list) == 3:
                reads = src_regs
            else:
                reads = dst_regs + src_regs

        for r in reads:
            if r in LOW_REGS and r not in written and r not in inputs:
                inputs.append(r)
        for r in writes:
            if r in LOW_REGS:
                written.add(r)

    return {
        "pushed": sorted(pushed),
        "inputs": inputs,
        "uses_sl": uses_sl,
        "callees": callees,
    }


def find_flag_callers(label: str) -> tuple[int, list[str]]:
    bl_pat = re.compile(rf"\bbl\s+{re.escape(label)}\b")
    total_callers = 0
    flag_callers: list[str] = []

    for path in sorted(ASM_DIR.glob("*.s")):
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        for i, line in enumerate(lines):
            if not bl_pat.search(line):
                continue
            total_callers += 1
            for j in range(i + 1, min(len(lines), i + 5)):
                nxt = lines[j].split("@", 1)[0].strip()
                if not nxt or nxt.startswith(".") or nxt.endswith(":"):
                    continue
                if FLAG_CLOBBER_RE.match(nxt) or nxt.startswith("bl "):
                    break
                if COND_BRANCH_RE.match(nxt):
                    flag_callers.append(f"{path.name}:{j + 1}: {nxt}")
                    break
    return total_callers, flag_callers


def main() -> int:
    if len(sys.argv) < 2:
        print("Usage: python3 tools/contract.py <symbol_or_hex_addr> [...]")
        return 1

    name_to_addr, addr_to_name = load_names()
    for arg in sys.argv[1:]:
        if re.fullmatch(r"(0x)?[0-9A-Fa-f]{8}", arg):
            addr = arg.replace("0x", "").replace("0X", "").upper()
            sym = addr_to_name.get(addr, f"sub_{addr}")
        else:
            sym = arg
            addr = name_to_addr.get(sym, "")
        label = f"sub_{addr}" if addr else sym
        path, body = find_function_body(label)
        if not path:
            print(f"== {sym} ({label}): NOT FOUND in asm/*.s ==")
            continue
        info = analyze_body(body)
        total_callers, flag_callers = find_flag_callers(label)
        print(f"== {sym} (0x{addr or '????????'}, {path.name}) ==")
        print(f"  inputs (approx): {', '.join(info['inputs']) or 'none'}"
              + (" + sl (Toolkit)" if info["uses_sl"] else ""))
        print(f"  preserved (push): {', '.join(info['pushed']) or 'leaf (none)'}")
        print(f"  callees: {', '.join(info['callees']) or 'none (leaf)'}")
        print(f"  callers: {total_callers} total, {len(flag_callers)} branch on CPSR flags")
        for fc in flag_callers[:5]:
            print(f"    flag-branch: {fc}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

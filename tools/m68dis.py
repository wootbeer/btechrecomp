#!/usr/bin/env python3
"""Disassemble 68000 code from a Genesis ROM.

Usage: python3 tools/m68dis.py <rom.bin> <hex address> <instruction count>
Needs Capstone (pip install capstone). Prints address, bytes and instruction.
"""
import sys

import capstone


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__.strip())
    rom = open(sys.argv[1], "rb").read()
    addr = int(sys.argv[2], 16)
    count = int(sys.argv[3])
    md = capstone.Cs(capstone.CS_ARCH_M68K,
                     capstone.CS_MODE_BIG_ENDIAN | capstone.CS_MODE_M68K_000)
    for insn in md.disasm(rom[addr:addr + count * 10], addr):
        raw = rom[insn.address:insn.address + insn.size].hex()
        print("%06X  %-20s %s %s" % (insn.address, raw, insn.mnemonic, insn.op_str))
        count -= 1
        if count == 0:
            break


if __name__ == "__main__":
    main()

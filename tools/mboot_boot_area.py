#!/usr/bin/env python3
"""Boot area (0x0000-0x3FFF) with m-bootloader in it, built on the host.

A port of M-Flasher 0.9.4 `build_short_boot_area` (src/formats.rs): the flash header and file table
of an existing boot area are kept, uboot.boot is replaced, and the configuration is cut to the chip-key
record plus the fixed settings at 0x3FA0. `--check` compares the result with a boot area M-Flasher wrote.

  mboot_boot_area.py --flash BEFORE.bin --boot fm1-uboot.boot --output area.bin [--check AFTER.bin]
"""
import argparse
import binascii
import hashlib
import struct
from pathlib import Path

BOOT_AREA, BOOT_AT, CONFIG_AT, CONFIG_KEY = 0x4000, 0xA0, 0x3FA0, 34
CONFIG_SIZE = BOOT_AREA - CONFIG_AT
CONFIG_SETTINGS = (b"\x04OSC\0OSC0" b"\x04OSC_FREQ\0\x00\x36\x6E\x01" b"\x04SYS_CLK\0\x00\x2A\x75\x15"
                   b"\x04HSB_DIV\0\x01\0\0\0" b"\x04LSB_DIV\0\x02\0\0\0")
assert len(CONFIG_SETTINGS) == CONFIG_SIZE - CONFIG_KEY


def crc16(d):
    return binascii.crc_hqx(bytes(d), 0)


def enc(data, key=0xFFFF):
    out = bytearray()
    for b in data:
        out.append(b ^ (key & 255))
        key = ((key << 1) ^ (0x1021 if key & 0x8000 else 0)) & 0xFFFF
    return bytes(out)


def table(flash):
    h = enc(flash[:32])
    if crc16(h[2:]) != struct.unpack_from('<H', h)[0]:
        raise ValueError('flash header invalid')
    out = []
    for a in range(0x20, BOOT_AT, 0x20):
        e = enc(flash[a:a + 32])
        if crc16(e[2:]) != struct.unpack_from('<H', e)[0]:
            break
        crc, addr, size = struct.unpack_from('<HII', e, 2)
        out.append({'raw': e, 'crc': crc, 'addr': addr, 'len': size, 'name': e[16:32].split(b'\0')[0].decode()})
    return out


def bankcb(boot):
    bank, size, _, _, offset, pcrc, hcrc = struct.unpack_from('<HHHHIHH', boot)
    if bank != 1 or crc16(boot[:14]) != hcrc or offset + size > len(boot) or crc16(boot[offset:offset + size]) != pcrc:
        raise ValueError('not a valid bootloader container')
    p = boot[offset:offset + size]
    if p[0x40:0x48] != b'AC79BLID':
        raise ValueError('not m-bootloader')
    return p[0x48:0x50].split(b'\0')[0].decode(), p[0x50:0x70].split(b'\0')[0].decode()


def entry(raw, crc, addr=None, size=None):
    e = bytearray(raw)
    struct.pack_into('<H', e, 2, crc)
    if addr is not None:
        struct.pack_into('<I', e, 4, addr)
    if size is not None:
        struct.pack_into('<I', e, 8, size)
    struct.pack_into('<H', e, 0, crc16(e[2:]))
    return enc(e)


def build(flash, boot):
    if len(boot) > CONFIG_AT - BOOT_AT:
        raise ValueError('bootloader too large')
    t = table(flash)
    if len(t) < 3 or t[0]['name'] != 'uboot.boot' or t[0]['addr'] != BOOT_AT:
        raise ValueError('no valid file table')
    at, n = t[1]['addr'], t[1]['len']
    if t[1]['name'] != 'isd_config.ini' or not 0x38D0 <= at <= BOOT_AREA or n < CONFIG_KEY or n > BOOT_AREA - at:
        raise ValueError('isd_config not safely in the boot area')
    if any(e['addr'] < BOOT_AREA for e in t[2:]):
        raise ValueError('other data in the boot area')
    key = flash[at:at + CONFIG_KEY]
    if crc16(key[:32]) != struct.unpack_from('<H', key, 32)[0]:
        raise ValueError('chip-key record damaged')
    blob = key + CONFIG_SETTINGS
    area = bytearray(b'\xFF' * BOOT_AREA)
    area[:BOOT_AT] = flash[:BOOT_AT]
    area[0x20:0x40] = entry(t[0]['raw'], crc16(boot), size=len(boot))
    area[0x40:0x60] = entry(t[1]['raw'], crc16(blob), CONFIG_AT, CONFIG_SIZE)
    area[BOOT_AT:BOOT_AT + 16] = enc(boot[:16])
    area[BOOT_AT + 16:BOOT_AT + len(boot)] = enc(boot[16:])
    area[CONFIG_AT:] = blob
    return bytes(area)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--flash', type=Path, required=True)
    ap.add_argument('--boot', type=Path, required=True)
    ap.add_argument('--output', type=Path)
    ap.add_argument('--check', type=Path)
    a = ap.parse_args()
    boot = a.boot.read_bytes()
    area = build(a.flash.read_bytes(), boot)
    print('bootloader', bankcb(boot), 'sha256', hashlib.sha256(boot).hexdigest())
    print('boot area sha256', hashlib.sha256(area).hexdigest())
    if a.check:
        ref = a.check.read_bytes()[:BOOT_AREA]
        diff = [i for i in range(BOOT_AREA) if area[i] != ref[i]]
        print('check:', 'identical' if not diff else f'{len(diff)} bytes differ, first at {diff[0]:#x}')
        if diff:
            raise SystemExit(1)
    if a.output:
        a.output.write_bytes(area)


if __name__ == '__main__':
    main()

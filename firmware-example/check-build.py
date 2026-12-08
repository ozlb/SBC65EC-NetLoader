"""Validate protected regions and report this target's linked flash/RAM footprint."""
from pathlib import Path
import argparse
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--fram-readonly', action='store_true')
parser.add_argument('--imnodes-runtime', action='store_true')
parser.add_argument('--native-output', type=Path, help='Generated-C firmware output directory')
parser.add_argument('--web-image', type=Path, help='Optional web image to fingerprint')
args = parser.parse_args()
web_image = args.web_image if args.web_image else ROOT / 'build/web/monitor.img'
if args.web_image and not web_image.is_file():
    parser.error('The explicitly selected web image does not exist')
OUT = ROOT / 'build'
name = 'native-runtime'
if args.imnodes_runtime:
    OUT = ROOT / 'build/bln100-imnodes-runtime'
    name = 'imnodes-runtime'
if args.native_output:
    OUT = args.native_output
    name = 'native-runtime'
image = OUT / (name + '.hex')
mapping = (OUT / (name + '.map')).read_text()
# PIC18 16-bit Timer0 commits the buffered high byte when LOW is written.
# Check the actual emitted instructions, including both startup and rearming.
timer_writes = re.findall(
    r'^\s*(?:CLRF|MOVWF)\s+(_TMR0[HL])\b',
    (OUT / 'smoke.asm').read_text(), re.M | re.I)
assert timer_writes == ['_TMR0H', '_TMR0L'] * 2, \
    'Timer0 must be initialized and rearmed HIGH before LOW'
memory, base, eof = {}, 0, False
for line in image.read_text().splitlines():
    assert line.startswith(':'), 'Invalid Intel HEX record'
    record = bytes.fromhex(line[1:])
    assert len(record) == record[0] + 5 and sum(record) % 256 == 0, 'Invalid HEX checksum/size'
    size, address, kind = record[0], int.from_bytes(record[1:3], 'big'), record[3]
    data = record[4:4 + size]
    assert not eof, 'Records after EOF'
    if kind == 4:
        base = int.from_bytes(data, 'big') << 16
    elif kind == 0:
        start = base + address
        assert 0x800 <= start and start + size <= 0x18000, 'Protected/non-application region present'
        for offset, byte in enumerate(data):
            assert start + offset not in memory, 'Overlapping HEX records'
            memory[start + offset] = byte
    elif kind == 1:
        eof = True
    else:
        raise AssertionError('Unexpected HEX record type')
assert eof and 0x800 in memory, 'Missing EOF or BLN application entry'
sections = [
    (int(match[1], 16), int(match[2], 16))
    for match in re.finditer(
        r'^\s*\S+\s+(?:udata|idata)\s+0x([0-9a-f]+)\s+data\s+0x([0-9a-f]+)',
        mapping, re.M | re.I)
    if int(match[1], 16) < 0xf60
]
ram = sum(size for _, size in sections)
flash = int(re.search(r'(\d+) program addresses used', mapping)[1])
assert flash == len(memory), 'Map and HEX flash counts disagree'
assert all(address + size <= 0xf60 for address, size in sections), 'RAM overlaps SFRs'
report = {
    'target': 'BlockutsNative' if args.native_output else 'ImNodesRuntime' if args.imnodes_runtime else 'AdcLedHttp-FramReadOnly' if args.fram_readonly else 'AdcLedHttp',
    'fram_readonly_enabled': args.fram_readonly,
    'flash_bytes': flash,
    'application_flash_budget_bytes': 0x17800,
    'application_flash_unallocated_bytes': 0x17800 - flash,
    'allocated_ram_including_reserved_stack_bytes': ram,
    'reserved_software_stack_bytes': 256,
    'device_gpr_bytes': 0xf60,
    'gpr_unallocated_bytes': 0xf60 - ram,
    'hex_sha256': hashlib.sha256(image.read_bytes()).hexdigest(),
    'monitor_img_sha256': hashlib.sha256(web_image.read_bytes()).hexdigest() if web_image.is_file() else None,
    'monitor_image_present': web_image.is_file(),
    'protected_regions': 'No bootloader, device configuration or internal EEPROM records',
    'hardware_tested': False,
    'timer0_high_before_low_verified_in_assembly': True,
    'note': 'Arithmetic headroom, not measured runtime stack high-water or guaranteed future graph capacity',
}
(OUT / 'resources.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report, indent=2))

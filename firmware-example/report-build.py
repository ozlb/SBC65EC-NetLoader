"""Validate complete HEX bounds/checksums and report compiler allocation fairly."""
import argparse
import hashlib
import json
from pathlib import Path
import re

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build',type=Path,required=True)
parser.add_argument('--compiler',choices=['xc8','sdcc'],required=True)
parser.add_argument('--optimization',default='default')
args=parser.parse_args()
image=args.build/'native-runtime.hex';memory={};base=0;eof=False
for line in image.read_text().splitlines():
    record=bytes.fromhex(line[1:]);assert line.startswith(':') and len(record)==record[0]+5 and sum(record)%256==0
    assert not eof
    length,address,kind=record[0],int.from_bytes(record[1:3],'big'),record[3]
    if kind==4:base=int.from_bytes(record[4:6],'big')<<16
    elif kind==0:
        assert 0x800<=base+address and base+address+length<=0x18000,'Protected/non-application HEX data'
        for i,value in enumerate(record[4:4+length]):
            assert base+address+i not in memory,'Overlapping HEX records'
            memory[base+address+i]=value
    elif kind==1:eof=True
    else:raise AssertionError('Unsupported HEX record type')
assert eof and all(address in memory for address in range(0x800,0x804)),'Missing relocated entry'
mapping=(args.build/'native-runtime.map').read_text()
if args.compiler=='xc8':
    totals=mapping.split('TOTAL           Name',1)[1].split('SEGMENTS',1)[0]
    rows=re.findall(r'^\s+\S+\s+([0-9A-F]+)\s+([0-9A-F]+)\s+([0-9A-F]+)\s+([01])\s*$',totals,re.M)
    ram=set()
    for address,load,length,space in rows:
        if space=='1':
            start,size=int(address,16),int(length,16)
            assert start+size<=0xf60,'Data section overlaps SFRs'
            ram.update(range(start,start+size))
    assert ram,'Missing XC8 RAM allocation'
    allocated=len(ram);reserved=0
    ram_note='XC8 linked allocation includes its compiler-managed compiled stack; peak runtime stack is not measured'
else:
    allocated=sum(int(size,16) for address,size in re.findall(r'^\s*\S+\s+(?:udata|idata)\s+0x([0-9a-f]+)\s+data\s+0x([0-9a-f]+)',mapping,re.M|re.I) if int(address,16)<0xf60)
    assert int(re.search(r'(\d+) program addresses used',mapping)[1])==len(memory)
    reserved=256;ram_note='SDCC linked allocation includes a separate 256-byte reserved software stack; peak is not measured'
assert 0<allocated<=3936
source=Path(__file__).parent
hashes={str(p.relative_to(source)).replace('\\','/'):hashlib.sha256(p.read_bytes()).hexdigest()
        for folder in ['src','generated'] for p in (source/folder).rglob('*') if p.suffix in ['.c','.h']}
for name in ['compiler-port.h','example-config.h']:
    path=source/name
    if path.exists():hashes[name]=hashlib.sha256(path.read_bytes()).hexdigest()
report=dict(compiler=args.compiler,optimization=args.optimization,hardware_tested=False,
    flash_bytes=len(memory),flash_span_bytes=max(memory)-0x800+1,application_flash_budget_bytes=96256,
    application_flash_unallocated_bytes=96256-len(memory),allocated_ram_bytes=allocated,gpr_unallocated_bytes=3936-allocated,
    separately_reserved_stack_bytes=reserved,ram_note=ram_note,hex_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
    generated_source_hashes=hashes,protected_regions_valid=True)
lock_path=source.parent/'toolchains/compiler-lock.json'
if lock_path.exists():
    lock=json.loads(lock_path.read_text())
    report['compiler_version']=lock['xc8' if args.compiler=='xc8' else 'sdcc_legacy']['version']
    if args.compiler=='xc8':report['device_pack_version']=lock['dfp']['version']
(args.build/'resources.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

"""Compare available CI results without equating different stack accounting."""
import argparse
import json
from pathlib import Path
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--results',type=Path,required=True)
args=parser.parse_args()
rows=[]
for path in args.results.rglob('resources.json'):
    report=json.loads(path.read_text());report['artifact']=str(path.parent);rows.append(report)
if rows:
    assert all(r['generated_source_hashes']==rows[0]['generated_source_hashes'] for r in rows), 'Compiler inputs differ; comparison refused'
lines=['# Compiler comparison','', '| Compiler | Optimization | Occupied Flash | Allocated RAM | Separate reserved stack |','|---|---|---:|---:|---:|']
for report in rows:lines.append(f"| {report['compiler']} | {report['optimization']} | {report['flash_bytes']} | {report['allocated_ram_bytes']} | {report['separately_reserved_stack_bytes']} |")
lines+=['','Flash is occupied HEX data, not the span between lowest/highest addresses.','RAM/stack accounting differs: see each resources.json; no runtime stack peak is measured.','CI validates build/HEX regions; CI does not qualify hardware execution.']
args.results.mkdir(parents=True,exist_ok=True)
(args.results/'comparison.md').write_text('\n'.join(lines)+'\n')
(args.results/'comparison.json').write_text(json.dumps(rows,indent=2)+'\n')
print('\n'.join(lines))

"""Run a compiler build with complete logs, then validate its HEX/resources."""
import argparse
from pathlib import Path
import subprocess
import sys

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--compiler',choices=['xc8','sdcc-legacy'],default='xc8')
parser.add_argument('--sdk',type=Path,required=True)
parser.add_argument('--optimization',default='Os')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
example=root/'firmware-example'
script=example/('build.ps1' if args.compiler=='xc8' else 'build-sdcc-legacy.ps1')
command=['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',str(script),
    '-ToolchainDirectory',str(args.sdk.resolve()),'-OutputDirectory',str(example/'build')]
if args.compiler=='xc8':command+=['-Optimization',args.optimization]
with (example/'build.log').open('w') as log:
    process=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT)
if process.returncode:
    print((example/'build.log').read_text(errors='replace'))
    raise SystemExit(process.returncode)
subprocess.run([sys.executable,str(example/'report-build.py'),'--build',str(example/'build'),
    '--compiler','xc8' if args.compiler=='xc8' else 'sdcc','--optimization',args.optimization if args.compiler=='xc8' else 'obsolete-default'],check=True)

"""Validate the default XC8 image, with legacy command-line compatibility."""
import argparse
from pathlib import Path
import subprocess
import sys
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--native-output',type=Path,default=Path(__file__).parent/'build')
parser.add_argument('--fram-readonly',action='store_true')
args=parser.parse_args()
mapping=(args.native_output/'native-runtime.map').read_text()
compiler='xc8' if 'Microchip MPLAB XC8' in mapping else 'sdcc'
subprocess.run([sys.executable,str(Path(__file__).parent/'report-build.py'),'--build',str(args.native_output),'--compiler',compiler],check=True)

"""Package only the uploader executable and notes, with revision and checksums.

Notes: ../docs/github-actions.md#uploader-artifacts. No captures/credentials included.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--binary', type=Path, required=True)
parser.add_argument('--platform', required=True, choices=['windows-x64', 'linux-x64', 'linux-arm64'])
parser.add_argument('--output', type=Path, default=ROOT / 'dist')
parser.add_argument('--revision', default=os.environ.get('GITHUB_SHA', 'local-unversioned'))
args = parser.parse_args()
binary = args.binary.read_bytes()
metadata = {'platform': args.platform, 'revision': args.revision,
            'binary_sha256': hashlib.sha256(binary).hexdigest(),
            'hardware_profile': 'SBC65EC HW2.11 / PIC18F6627 / BLN1.0',
            'hardware_validation': 'See TEST_RESULTS.md; a CI build is not a board test'}
files = {('sbc-netloader.exe' if args.platform.startswith('windows') else 'sbc-netloader'): binary}
for name in ('README.md', 'PROTOCOL.md', 'TEST_RESULTS.md'):
    files[name] = (ROOT / name).read_bytes()
files['build-info.json'] = (json.dumps(metadata, indent=2) + '\n').encode()
files['SHA256SUMS.txt'] = ''.join(hashlib.sha256(data).hexdigest() + '  ' + name + '\n'
                                    for name, data in files.items()).encode()
args.output.mkdir(parents=True, exist_ok=True)
path = args.output / ('sbc-netloader-' + args.platform + '.zip')
with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED) as archive:
    for name, data in files.items():
        info = zipfile.ZipInfo(name, date_time=(2026, 12, 7, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = (0o100755 if name.startswith('sbc-netloader') else 0o100644) << 16
        archive.writestr(info, data)
path.with_suffix('.zip.sha256').write_text(hashlib.sha256(path.read_bytes()).hexdigest() + '  ' + path.name + '\n')
print(path)

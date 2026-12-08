"""Download pinned upstream compiler dependencies; no manual SDK URL needed."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import ssl
import subprocess
import tarfile
import urllib.error
import urllib.request
import zipfile

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--compiler',choices=['xc8','sdcc-legacy'],default='xc8')
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--cache',type=Path)
parser.add_argument('--seven-zip')
args=parser.parse_args()
lock=json.loads((Path(__file__).parent/'compiler-lock.json').read_text())
args.output.mkdir(parents=True,exist_ok=True)
cache=args.cache or args.output/'downloads';cache.mkdir(parents=True,exist_ok=True)


def download(key):
    entry=lock[key];target=cache/entry['url'].rsplit('/',1)[1]
    if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest()==entry['sha256']:return target
    urls=[entry['url']]
    if 'netix.dl.sourceforge.net' in entry['url']:
        urls += [entry['url'].replace('netix.dl.sourceforge.net',host) for host in ['phoenixnap.dl.sourceforge.net','pilotfiber.dl.sourceforge.net']]
    for url in urls:
        try:
            try:response=urllib.request.urlopen(url,timeout=90)
            except urllib.error.URLError as error:
                if not isinstance(error.reason,ssl.SSLCertVerificationError):raise
                # Verified Mozilla roots handle hosts with incomplete local CA chains.
                # Certificate verification remains enabled; content is additionally pinned.
                roots=cache/'mozilla-ca.pem'
                with urllib.request.urlopen('https://curl.se/ca/cacert.pem',timeout=30) as data:roots.write_bytes(data.read())
                response=urllib.request.urlopen(url,context=ssl.create_default_context(cafile=str(roots)),timeout=90)
            with response,target.open('wb') as output:
                while chunk:=response.read(1024*1024):output.write(chunk)
            if hashlib.sha256(target.read_bytes()).hexdigest()!=entry['sha256']:raise RuntimeError('Checksum mismatch: '+key)
            print('Verified',key,entry['version'],flush=True);return target
        except Exception as error:last=error
    raise RuntimeError('Cannot download '+key+': '+str(last))


if args.compiler=='xc8':
    archive=download('xc8')
    with tarfile.open(archive) as source:source.extractall(args.output,filter='data')
    with zipfile.ZipFile(download('dfp')) as source:source.extractall(args.output/'dfp')
    subprocess.run([str(args.output/'xc8-v4.00/bin/xc8-cc.exe'),'--version'],check=True)
else:
    seven=args.seven_zip or shutil.which('7z') or r'C:\Program Files\7-Zip\7z.exe'
    if not Path(seven).is_file():raise RuntimeError('7-Zip is required to extract the legacy NSIS archives')
    for key,name in [('sdcc_legacy','sdcc'),('gputils_legacy','gputils')]:
        subprocess.run([seven,'x','-y','-o'+str(args.output/'tools'/name),str(download(key))],check=True)
    subprocess.run([str(args.output/'tools/sdcc/bin/sdcc.exe'),'--version'],check=True)
    subprocess.run([str(args.output/'tools/gputils/bin/gplink.exe'),'--version'],check=True)
(args.output/'installed-toolchains.json').write_text(json.dumps(dict(profile=args.compiler,lock=lock),indent=2)+'\n')

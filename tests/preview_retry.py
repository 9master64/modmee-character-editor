"""Renderer selection and batch isolation. No browser or game files needed."""
import os
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch
from PIL import Image

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools/previews'))
import generate

rows={'key':dict(body='female',state='44e21c90',item='12345678')}
a=SimpleNamespace(node='node',three='three',browsers=[Path('edge'),Path('chrome')])
calls=[]
def run(cmd,**kwargs):
    browser,dest,mode=cmd[2],Path(cmd[4]),cmd[-1]
    calls.append((browser,mode))
    dest.mkdir()
    output=dest/'A/female/44e21c90/12345678.png'
    output.parent.mkdir(parents=True)
    if (browser,mode)==('edge','default'):
        output.write_bytes(b'partial')
        (dest/'error.json').write_text('{"error":"WebGL2 unavailable"}')
        return SimpleNamespace(returncode=1)
    (dest/'complete.json').write_text('{"failed":[],"rendered":{"A":1}}')
    if browser=='chrome':
        Image.new('RGBA',(192,192),(30,140,190,255)).save(output)
    return SimpleNamespace(returncode=0)

def attempt():
    origin=Path.cwd()
    with TemporaryDirectory() as folder,patch.object(generate.sp,'run',run):
        try:
            os.chdir(folder)
            return generate.render_cards(a,'story',rows)
        finally:
            os.chdir(origin)
assert attempt()==Path('retry-2')
assert calls==[('edge','default'),('edge','software'),('chrome','default')]
calls.clear()
assert attempt()==Path('cards') and calls==[('chrome','default')]
a.browsers=[Path('edge')]
calls.clear()
try:attempt()
except RuntimeError as e:assert 'No renderer' in str(e)
else:raise AssertionError('accepted incomplete batch')
assert calls==[('edge','default'),('edge','software')]
print('PASS isolated retries, missing picture rejection, sticky success and explicit browser')

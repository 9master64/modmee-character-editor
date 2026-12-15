"""Cross-check the importer and runtime without game assets."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools/characters'))
import pack
import slot_contract
from gta6imp.name64 import name64
from gta6imp.autokit import joaat
from gta6imp.autofit import load_rig,REFERENCES

src = root / 'source/src'
assert '#include "slot_profiles.inc"' in (src/'characters/arms.inc').read_text()
assert '#include "characters/slot_kits.inc"' in (src/'imported.inc').read_text()
cpp = (src/'characters/slot_profiles.inc').read_text()
front = (src/'characters/slot_kits.inc').read_text()
slots=pack.slots()
assert [s['i'] for s in slots]==list(range(8))
assert len({k for s in slots for k in s['keys']+s['names']})==64
assert len({s['kit'] for s in slots})==8
with TemporaryDirectory() as tmp:
    d=Path(tmp)
    for i,s in enumerate(slots):
        assert joaat(s['stem'])==s['kit']
        base=s['stem']+'_whole'
        assert joaat(base)==s['mesh']
        assert s['names']==[name64(base+lod) for lod in ('','+hi','+lo')]
        assert f"0x{s['kit']:08x}u" in front
        line=next(line for line in cpp.splitlines() if s['stem'] in line)
        keys=s['names']+sorted(s['keys'])+[s['keys'][-1]]
        assert f"0x{s['kit']:08x}u" in line
        for key in keys:
            _,sep,line=line.partition(f'0x{key:016x}ULL')
            assert sep
        slot=d/str(i)
        (slot/'pack').mkdir(parents=True)
        (slot/'custom.txt').write_text('Test')
        try:pack.select(d,i)
        except ValueError:pass
        else:raise AssertionError('Selected an incomplete slot')
        (slot/'pack/verified.txt').touch()
        pack.select(d,i)
        assert (d/'selected.txt').read_text().split()==[str(i),str(s['kit'])]
    for name in REFERENCES:(d/(name+'.zdd')).write_bytes(b'wrong resource')
    try:load_rig(d,'fr1')
    except ValueError as e:assert 'Wrong reference' in str(e)
    else:raise AssertionError('Wrong game resources accepted')
print('PASS eight import slots, 64 distinct keys, selection and rig guards')

assert pack.joint_map(["root=Hips", "Body:chest=Chest"]) == {"root": "Hips", "Body:chest": "Chest"}
for bad in [["root=other"], ["root=Hips", "hip=Hips"], ["root=Hips", "root=Neck"], ["=Head"]]:
    try:
        pack.joint_map(bad)
    except ValueError:
        pass
    else:
        raise AssertionError("Invalid joint map accepted")
print("PASS joint overrides and ambiguous or invalid mappings")

for name, text in slot_contract.render(slots).items():
    assert (src/'characters'/name).read_text() == text, name

with TemporaryDirectory() as tmp:
    path = Path(tmp)/'invalid.json'
    def reject(text):
        path.write_text(text)
        try:
            slot_contract.load(path)
        except ValueError:
            return
        raise AssertionError('Invalid slot manifest accepted')
    reject('{"version":1,"version":1,"rig":"fr1","slots":' + json.dumps(slots) + '}')
    for version, rig, rows in [(2,'fr1',slots), (True,'fr1',slots), (1,'mr1',slots), (1,'fr1',slots[:-1])]:
        reject(json.dumps(dict(version=version,rig=rig,slots=rows)))
    for patch in [dict(i=True),dict(extra=0),dict(names=[]),dict(keys=[1]*5),
                  dict(keys=slots[1]['keys']),dict(keys=[2**64,1,2,3,4]),dict(kit=45),
                  dict(mesh=0),dict(seed=slots[1]['seed']),dict(stem='bad')]:
        reject(json.dumps(dict(version=1,rig='fr1',slots=[dict(slots[0],**patch), *slots[1:]])))
print("PASS both generated tables and 15 invalid slot manifests")

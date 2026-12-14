"""Cross-check the importer and runtime without game assets."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools/characters'))
import pack
from gta6imp.name64 import name64
from gta6imp.autokit import joaat
from gta6imp.autofit import load_rig,REFERENCES

cpp=(root/'source/src/characters/arms.inc').read_text()
front=(root/'source/src/imported.inc').read_text()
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

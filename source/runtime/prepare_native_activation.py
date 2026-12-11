"""Generate explicit ManualSleep identities from original object flags only."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def generate():
    objects=json.loads((ROOT/'extracted/objects.json').read_text())['Items']
    ids=sorted(int(oid)for oid,data in objects.items()if oid.isdigit()and data['Header']['Type']==2
               and data['Properties']['ObjectFlags']['Value']&32768
               and not data['Properties']['ObjectFlags']['Value']&16384)
    assert ids and len(ids)==len(set(ids))
    text='/* Original explicit ManualSleep=bit15, NeverSleep=bit14; active sprites only. */\n'
    text+='static const int wf_manual_sleep_objects[]={'+','.join(map(str,ids))+'};\n'
    automatic=sorted(int(oid)for oid,data in objects.items()if oid.isdigit()and data['Header']['Type']==2
                     and not data['Properties']['ObjectFlags']['Value']&(8192|32768))
    text+='/* Far-kill eligible sprites: no NeverKill(bit13) or ManualSleep(bit15). */\n'
    text+='static const int wf_auto_kill_objects[]={'+','.join(map(str,automatic))+'};\n'
    path=ROOT/'native/source/object_activation_data.h'
    if not path.exists()or path.read_text()!=text:path.write_text(text)
    print('MANUAL_SLEEP_OBJECTS='+str(len(ids))+' FAR_KILL_ELIGIBLE='+str(len(automatic)),flush=True)
if __name__=='__main__':generate()

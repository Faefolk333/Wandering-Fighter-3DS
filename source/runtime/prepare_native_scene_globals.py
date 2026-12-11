"""Checked global identity/limits; no scene positions, masks or save-file writes."""
from stage_runner import ROOT,objects

def generate():
    identities={};definitions=[]
    for key,d in sorted(objects.items(),key=lambda item:int(item[0])):
        if not d['Header']['ObjectFlags']['Value']&4:continue
        kind=d['Header']['Type']
        if kind not in (2,7):raise ValueError('unhandled global kind')
        identity=(d['Name'],kind);canonical=identities.setdefault(identity,int(key))
        p=d['Properties']['ObjectValue']
        definitions.append('{%d,%d,%s,%.17g,%.17g}'%(int(key),canonical,'true' if kind==7 else 'false',p['Minimum'] if kind==7 else 0,p['Maximum'] if kind==7 else 0))
    if len(identities)>64:raise ValueError('global capacity')
    (ROOT/'native/source/scene_global_data.h').write_text('/* Original GlobalObject header flags, canonical name/type identities. */\nstatic const GlobalDefinition global_definitions[]={'+','.join(definitions)+'};\n')
    print('Checked',len(definitions),'global definitions,',len(identities),'canonical identities; no native package')

if __name__=='__main__':generate()

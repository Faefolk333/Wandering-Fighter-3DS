"""Restricted INI subset used by original rules; disk flush is explicit."""
import copy,os,re,tempfile
from dataclasses import dataclass
from pathlib import Path

def logical_name(name):
    if not isinstance(name,str) or not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_. -]{0,62}',name):
        raise ValueError('unsupported save name; paths are not allowed')
    return name

def parse_ini(text):
    sections={};group=''
    for line in text.lstrip('\ufeff').splitlines():
        line=line.strip()
        if not line or line.startswith((';','#')):continue
        if line.startswith('[') and line.endswith(']'):
            group=line[1:-1];sections.setdefault(group,{})
        elif '=' in line:
            item,value=line.split('=',1)
            sections.setdefault(group,{})[item.strip()]=value.strip()
        else:raise ValueError('unsupported INI line')
    return sections

def serialize_ini(sections):
    lines=[]
    for group in sorted(sections,key=lambda name:name!=''):
        items=sections[group]
        if any(c in group for c in '\r\n[]'):raise ValueError('invalid INI group')
        if group:lines.append('['+group+']')
        for item,value in items.items():
            if any(c in item for c in '\r\n=') or any(c in str(value) for c in '\r\n'):
                raise ValueError('invalid INI item')
            lines.append(item+'='+str(value))
        lines.append('')
    return '\n'.join(lines)

@dataclass
class IniCursor:
    filename: str=''
    group: str=''
    item: str=''

class MemorySaveStore:
    def __init__(self):self.documents={};self.dirty=set()
    def load(self,name):
        logical_name(name);self.documents.setdefault(name,{})
    def get(self,cursor):
        value=self.documents.get(cursor.filename,{}).get(cursor.group,{}).get(cursor.item,'0')
        match=re.match(r'\s*([+-]?\d+)',str(value))
        return int(match.group(1)) if match else 0
    def put(self,cursor,item,value):
        if not cursor.filename:raise ValueError('save filename has not been selected')
        logical_name(cursor.filename)
        self.documents.setdefault(cursor.filename,{}).setdefault(cursor.group,{})[item]=str(int(value))
        self.dirty.add(cursor.filename)
    def snapshot(self):return copy.deepcopy(self.documents),self.dirty.copy()
    def restore(self,state):self.documents,self.dirty=state

class DirectorySaveStore(MemorySaveStore):
    """Opt-in backend. Never resolves original game paths or imports PC saves."""
    def __init__(self,root):
        super().__init__();self.root=Path(root).resolve()
        if not self.root.is_dir():raise ValueError('explicit save directory must already exist')
    def path(self,name):
        path=self.root/(logical_name(name)+'.ini')
        if path.resolve().parent!=self.root:raise ValueError('save target escaped selected directory')
        return path
    def load(self,name):
        path=self.path(name)
        if name not in self.documents:
            self.documents[name]=parse_ini(path.read_text(encoding='utf-8-sig')) if path.exists() else {}
    def flush(self):
        for name in sorted(self.dirty):
            target=self.path(name);text=serialize_ini(self.documents[name])
            # Stage output beside its destination, then atomically replace this
            # one save file. No original PC save directory is ever consulted.
            with tempfile.NamedTemporaryFile(mode='w',encoding='utf-8',dir=self.root,prefix='wf-save-',suffix='.tmp',delete=False) as output:
                temporary=Path(output.name)
                try:output.write(text);output.flush();os.fsync(output.fileno())
                except BaseException:
                    output.close();temporary.unlink(missing_ok=True);raise
            try:os.replace(temporary,target)
            finally:temporary.unlink(missing_ok=True)
            self.dirty.remove(name)

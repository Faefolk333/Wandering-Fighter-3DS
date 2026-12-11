"""Original EXE 0x222B handle-to-runtime-index table, never identity-guessed."""
import json
from pathlib import Path
from functools import lru_cache

@lru_cache(maxsize=1)
def table():
    data=json.loads((Path(__file__).resolve().parents[1]/'extracted/scene-handles.json').read_text())
    values=data['handles'];frames=data['frames']
    if len(frames)!=36 or len(values)!=36 or sorted(values)!=list(range(len(frames))) or any(f['index']!=i for i,f in enumerate(frames)):raise ValueError('invalid original frame handle table')
    return tuple(values)

def resolve(handle):
    values=table()
    if not isinstance(handle,int) or not 0<=handle<len(values):raise ValueError('invalid original frame handle')
    return values[handle]

def raw_handle(index):
    if not isinstance(index,int) or not 0<=index<len(table()):raise ValueError('invalid runtime scene index')
    return table().index(index)

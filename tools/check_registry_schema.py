"""Inventory the actual registry producers and guard literal app bindings.

The public typed write schema is the C++ control table. Read-only telemetry
types are declared at the producer call, and dynamic families are declared
below. No generated table is linked into the guest.
"""
from pathlib import Path
import argparse
import re
import sys
import os
os.chdir(Path(__file__).resolve().parents[1])
keys={}
kinds={'boolean':'Bool','integer':'Int','real':'Float','string':'String'}
def add(layer,path,typ,source):
    key=(layer,path)
    if key in keys and keys[key][0]!=typ:raise ValueError((key,keys[key],typ,source))
    keys[key]=(typ,source)
for p in list(Path('src/services').glob('*.cpp'))+list(Path('src/drivers').glob('*.cpp')):
    layer='Services' if p.parent.name=='services' else 'Drivers'
    owner={'orientation':'ORIENT','datetime':'DATETIME','logging':'LOG'}.get(p.stem,p.stem.upper())
    for k,t in re.findall(r'\bc\.push\(\s*"([^"]+)"\s*,\s*PocketOSValue::(boolean|integer|real|string)\(',p.read_text()):
        add(layer,f'/{owner}/{k}',kinds[t],str(p))
    for own,k,t in re.findall(r'\bc\.driver_push\(\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*PocketOSValue::(boolean|integer|real|string)\(',p.read_text()):
        add('Drivers',f'/{own}/{k}',kinds[t],str(p))
for p in [Path('src/core/pocket_os.cpp'),Path('src/core/bridge.cpp')]:
    for layer,path,t in re.findall(r'\b(core|driver|service|app)_registry\.set\(\s*"([^"]+)"\s*,\s*PocketOSValue::(boolean|integer|real|string)\(',p.read_text()):
        add({'core':'Core','driver':'Drivers','service':'Services','app':'Apps'}[layer],path,kinds[t],str(p))
controls={}
for service,key,t in re.findall(r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*Type::(\w+)\s*,',Path('src/pocketos/registry_schema.h').read_text()):
    path=f'/{service}/{key}'
    controls[path]=t
    if ('Services',path) not in keys:add('Services',path,t,'src/pocketos/registry_schema.h')
    elif keys['Services',path][0]!=t:raise ValueError(f'Control type disagrees with producer: {path}')
# Patterned keys declared by bounded loops.
for path,t,source in [('/THEME/c[0-5]','Int','src/services/theme.cpp'),('/LOG/view[0-6]','String','src/services/logging.cpp'),('/LOG/view[0-6]_meta','String','src/services/logging.cpp'),('/APPMGR/itemN_id','String','src/core/bridge.cpp'),('/APPMGR/itemN_name','String','src/core/bridge.cpp'),('/APPMGR/itemN_desc','String','src/core/bridge.cpp'),('/APPMGR/itemN_accent','Int','src/core/bridge.cpp'),('/SYSREG/count','Int','src/core/bridge.cpp'),('/SYSREG/row[0-6]_group','String','src/core/bridge.cpp'),('/SYSREG/row[0-6]_path','String','src/core/bridge.cpp'),('/SYSREG/row[0-6]_value','String','src/core/bridge.cpp')]:
    add('Services',path,t,source)
# The render profiler's stage names are the same bounded array used by VIDEO.
profile_header=Path('src/pocketos/render_profile.h').read_text()
profile_group=re.search(r'profile_names\[\]\s*=\s*\{([^}]*)\}',profile_header).group(1)
for stage in re.findall(r'"([^"]+)"',profile_group):
    for suffix in ('us','avg_us','peak_us'):
        add('Services',f'/VIDEO/profile_{stage}_{suffix}','Int','src/services/video.cpp')
add('Apps','/APP_ID/description','String','src/core/pocket_os.cpp')
def known(path):
    if ('Services',path) in keys:return True
    return bool(re.fullmatch(r'/APPMGR/item[0-9]+_(id|name|desc|accent)',path)
        or re.fullmatch(r'/THEME/c[0-5]',path) or re.fullmatch(r'/(?:LOG/view|SYSREG/row)[0-6](?:_meta|_group|_path|_value)?',path))

errors=[]
for p in Path('src/apps').rglob('*.cpp'):
    source=p.read_text()
    for service,key in re.findall(r'\.service_(?:bool|int|float|string)\(\s*"([^"]+)"\s*,\s*"([^"]+)"',source):
        if not known(f'/{service}/{key}'):errors.append(f'{p}: no known producer for /{service}/{key}')
    for typ,service,key in re.findall(r'\.service_set_(bool|int|float|string)\(\s*"([^"]+)"\s*,\s*"([^"]+)"',source):
        path=f'/{service}/{key}'
        if controls.get(path)!=typ.capitalize():errors.append(f'{p}: undeclared or wrongly typed public write {path}')
if errors:
    print('\n'.join(errors),file=sys.stderr);sys.exit(1)
units={'fps':'FPS','target_fps':'FPS','render_fps':'FPS','present_fps':'FPS','profile_render_fps':'FPS','profile_present_fps':'FPS','frame_ms':'ms','render_frame_ms':'ms','uptime_ms':'ms','draw_us':'us','loop_us':'us','blit_us':'us',
       'video_bytes':'B','state_bytes':'B','state_capacity':'B','framebuffer_bytes':'B','heap_total_bytes':'B','heap_free_bytes':'B',
       'cpu_mhz':'MHz','workload_pct':'%','cpu_load_pct':'%','brightness':'%','volume':'%','percent':'%','mv':'mV',
       'total_mb':'MiB','free_mb':'MiB','mb':'legacy target-defined','rotation':'degrees','orientation':'degrees','roll':'degrees','pitch':'degrees',
       'ax':'g','ay':'g','az':'g','ax_mps2':'m/s²','ay_mps2':'m/s²','az_mps2':'m/s²','gx':'deg/s','gy':'deg/s','gz':'deg/s','rssi':'dBm','width':'px','height':'px','mic_level':'0..1','hz':'Hz','ms':'ms','profile_changed_permille':'‰','profile_rotated_permille':'‰'}
lines=['# Registry key inventory','','Generated by `python3 tools/check_registry_schema.py` from producer calls, the typed public control schema and bounded dynamic families.',
       'RO means producer-owned; control means the C++ schema decides whether the target supports the write and whether it is editor-visible.',
       'A key may be absent until its enabled provider publishes it. Identical paths in different layers are distinct.',
       'The legacy SYSREG row family and count are on-demand projections, not stored keys. N is the registered application index.',
       '', '| Layer | Path | Type | Access | Unit | Producer / contract |','|---|---|---|---|---|---|']
for (layer,path),(typ,source) in sorted(keys.items()):
    unit='us' if path.startswith('/VIDEO/profile_') and path.endswith('_us') else units.get(path.rsplit('/',1)[-1],'—')
    lines.append(f'| {layer} | `{path}` | {typ} | {"control" if layer=="Services" and path in controls else "RO"} | {unit} | [{Path(source).name}](../{source}) |')
content='\n'.join(lines)+'\n'
parser=argparse.ArgumentParser()
parser.add_argument('--check',action='store_true')
args=parser.parse_args()
target=Path('doc/REGISTRY_KEYS.md')
if args.check:
    if not target.exists() or target.read_text()!=content:
        print('Registry inventory stale; run python3 tools/check_registry_schema.py',file=sys.stderr);sys.exit(1)
else:target.write_text(content)
print(f'Registry schema: {len(keys)} key definitions / families; literal application bindings checked')

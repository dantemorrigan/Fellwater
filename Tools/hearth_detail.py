"""Update only the local sky, then read the level texture dependency sizes."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
import unreal as u
from hearth import starlight, MAP, assets

starlight(refresh=True)
registry=u.AssetRegistryHelpers.get_asset_registry()
registry.wait_for_completion()
pending=[MAP]
seen=set()
opts=u.AssetRegistryDependencyOptions(include_hard_package_references=True,include_soft_package_references=True)
while pending:
    name=pending.pop()
    if name in seen or not name.startswith('/Game/'): continue
    seen.add(name)
    data=assets.find_asset_data(name)
    size=data.get_tag_value('Dimensions')
    if size:
        u.log(f'HEARTH SIZE {name} {size}')
    else:
        pending.extend(str(d) for d in registry.get_dependencies(name,opts) or [])
u.log(f'HEARTH CHECKED {len(seen)} packages')

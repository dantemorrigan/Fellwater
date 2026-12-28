"""Refresh the gatehouse finishes and the hand-placed banks around Blackspire."""
import sys
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from collections import defaultdict
from math import atan, degrees, sin, cos, radians
import unreal as u
from dale import actors, levels, groups, scan, transform, plant_paths, save, editor, xyz, Rot
from hearth import MAP
from hearth_survey import ground, offset
from blackspire import ashlar, masonry
from hearth_veil import upland

# Anchor, bearing and scale of each outcrop, from the bend to the barbicans.
BANKS = [
    (451,-7,32,1.1),(456,-11,82,1.5),(461,-6,-14,.88),(463,-15,54,1.7),
    (465,-9,136,1.15),(467,-5,12,.67),(468,-12,45,.84),
    (453,14,139,1.2),(459,9,54,.9),(462,14,132,1.48),(464,5,120,.73),
    (466,10,37,1.1),(467,7,-62,.65),(468,16,88,1.2),
    (471,22,42,1.6),(475,18,124,1.2),(478,13,68,.92),(473,30,35,1.4),
    (469,-22,118,1.3),(474,-17,-48,1.6),(474,-25,48,1.08),(472,-33,143,1.7),
    (481,41,75,1.43),(491,43,145,1.7),(504,40,-28,1.19),(514,43,24,1.6),
    (480,-39,52,1.78),(488,-44,112,1.55),(499,-41,19,1.24),(510,-44,76,1.7)
]

def dress():
    plants=plant_paths()
    banks, litter=defaultdict(list),defaultdict(list)
    for i,(x,y,yaw,k) in enumerate(BANKS):
        a=radians(yaw)
        def place(batch,path,r,t,angle,size,sink,height=1):
            px=x+k*(cos(a)*r-sin(a)*t)
            py=y+k*(sin(a)*r+cos(a)*t)
            if offset(px,py)<1.85: return
            b=radians(yaw+angle)
            def slope(dx,dy):
                return degrees(atan((ground(px+.25*dx,py+.25*dy)-ground(px-.25*dx,py-.25*dy))*2))
            s=size*k
            batch[path].append(transform(px,py,ground(px,py)-sink*s,yaw+angle,s,s,s*height,
                slope(cos(b),sin(b)),slope(sin(b),-cos(b))))
        place(banks,scan('IcelandicMossyRocks'),0,0,0,.81,.21,.76)
        place(banks,scan('HovsBeachRock'),1,.38,72,.72,.14)
        place(banks,plants['shrubs'][i%2],-.7,.86,19,1.13,.12)
        place(banks,plants['shrubs'][1-i%2],.61,1.1,124,.84,.11)
        place(banks,plants['shrubs'][i%2],-1.43,.24,66,.65,.09)
        for j,(r,t,s) in enumerate([(-1,-.74,.65),(-.39,-.92,.48),(1.4,.07,.71),(.95,-.55,.54)]):
            place(banks,plants['ferns'][j%len(plants['ferns'])],r,t,71*j,s,.05)
            place(litter,scan('MossyStonesPack_0'+str(j)),r*1.31,t*1.46,55*j,.51,.04)
        place(litter,scan('Branch_0'+str(i%3)),.27,-1.34,23,.73,.011)
    # Windblown fragments on the threshold and under the mouldings.
    for j,(x,y,a) in enumerate([(466,-3,51),(468,-4.3,95),(469,-2.5,22),(468,3.7,105),
                                (465,2.8,171),(463,-2.15,12),(461,2.5,83),(469,1.8,47)]):
        litter[scan('Branch_0'+str(j%3))].append(transform(x,y,ground(x,y)-.008,a,.57,.57,.57))
        litter[scan('MossyStonesPack_0'+str(j%4))].append(transform(x+.21,y,ground(x+.21,y)-.014,a,.38,.38,.29))
    for name,batch,end in [('Blackspire banks',banks,0),('Blackspire debris',litter,5900)]:
        old=[a for a in actors.get_all_level_actors() if str(a.get_folder_path())==name]
        if old: actors.destroy_actors(old)
        groups(name,batch,end)

if __name__=='__main__':
    if not editor.get_editor_world().get_path_name().startswith(MAP+'.'):
        if not levels.load_level(MAP): raise RuntimeError(MAP)
    texture=ashlar()
    masonry('M_Ashlar',texture,1.,.86)
    masonry('M_Archivolt',texture,.34,.28)
    dress()
    editor.set_level_viewport_camera_info(xyz(461,1,130.2),Rot(0,9,-25))
    save()
    upland()
    u.log('BLACKSPIRE FINISHED')

# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
import unreal, json, math, shutil
from pathlib import Path
ROOT=Path('D:/UnrealWorkspace/Study02')
MAP='/Game/Game/Maps/PostApo_Rifle_Test'
POLYGON=[(-9500,-5700),(-5700,-8200),(3800,-7800),(8300,-4600),(9300,1000),(7200,5100),(-3000,5200),(-8500,3200)]
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert level.load_level(MAP)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
water=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='Water')
water_center,water_extent=water.get_actor_bounds(False)
# Keep the entire convex arena inland, including a buffer before the water mesh.
assert max(y for x,y in POLYGON)+1500 < water_center.y-water_extent.y
backup=ROOT/'Saved/PostApo_Rifle_Test.before-arena.umap'
if not backup.exists(): shutil.copy2(ROOT/'Content/Game/Maps/PostApo_Rifle_Test.umap',backup)
for a in actors.get_all_level_actors():
    if a.get_actor_label() in ['LAN_Test_SpawnPlatform','LAN_Spawn_A','LAN_Spawn_B','CombatArea'] or 'ArenaSpawn' in [str(t) for t in a.tags]:
        actors.destroy_actor(a)
area=actors.spawn_actor_from_class(unreal.TriggerCombatArea,unreal.Vector())
area.set_actor_label('CombatArea')
area.set_folder_path('Gameplay/CombatArea')
spline=area.get_editor_property('Boundary')
spline.clear_spline_points(False)
for x,y in POLYGON: spline.add_spline_point(unreal.Vector(x,y,100),unreal.SplineCoordinateSpace.WORLD,False)
for i in range(len(POLYGON)): spline.set_spline_point_type(i,unreal.SplinePointType.LINEAR,False)
spline.set_closed_loop(True,True)
world.get_world_settings().set_editor_property('default_game_mode',unreal.TriggerCombatMode)
pawn=unreal.get_default_object(unreal.load_class(None,'/Game/Assets/Weapons/Rifle/Blueprints/BP_DemoCharacter.BP_DemoCharacter_C'))
r=pawn.capsule_component.get_scaled_capsule_radius()
hh=pawn.capsule_component.get_scaled_capsule_half_height()
def ground(x,y):
    hit=unreal.SystemLibrary.line_trace_single(world,unreal.Vector(x,y,5000),unreal.Vector(x,y,-2000),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,True,[],unreal.DrawDebugTrace.NONE)
    return hit.to_tuple() if hit else None
candidates=[]
for x in range(-10500,10501,500):
    for y in range(-8000,13501,500):
        if not area.contains_location(unreal.Vector(x,y,0)): continue
        hit=ground(x,y)
        if not hit or not hit[0] or hit[7].z<.92 or not isinstance(hit[9],unreal.Landscape): continue
        z=hit[5].z
        if z < -180: continue
        # Keep capsule away from slopes/ledges and put it on the terrain, never on roofs.
        near=[ground(x+dx,y+dy) for dx,dy in [(80,0),(-80,0),(0,80),(0,-80)]]
        if any(not v or not v[0] or abs(v[5].z-z)>25 for v in near): continue
        pos=unreal.Vector(x,y,max(v[5].z for v in near)+hh+8)
        overlap=unreal.SystemLibrary.capsule_trace_single(world,pos,pos+unreal.Vector(0,0,1),r+8,hh,unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[],unreal.DrawDebugTrace.NONE)
        if overlap and overlap.to_tuple()[0]: continue
        candidates.append(pos)
assert len(candidates)>=12, f'Only {len(candidates)} safe ground candidates'
# Distribute across the town, keeping a margin from the exit boundary.
def edge_distance(p):
    best=1e20
    for i,a in enumerate(POLYGON):
        b=POLYGON[(i+1)%len(POLYGON)]; dx=b[0]-a[0];dy=b[1]-a[1]
        t=max(0,min(1,((p.x-a[0])*dx+(p.y-a[1])*dy)/(dx*dx+dy*dy)))
        best=min(best,math.hypot(p.x-a[0]-t*dx,p.y-a[1]-t*dy))
    return best
candidates=[p for p in candidates if edge_distance(p)>1200]
hub=min(candidates,key=lambda p:(p.x-1500)**2+p.y**2)
def connected(p):
    floor=unreal.Vector(0,0,hh)
    path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,hub-floor,p-floor)
    return path and path.is_valid() and not path.is_partial() and all(area.contains_location(v) for v in path.path_points)
chosen=[hub]
while len(chosen)<12:
    p=max(candidates,key=lambda p:min((p-q).length_squared() for q in chosen))
    assert min((p-q).length() for q in chosen)>1500
    candidates.remove(p)
    if connected(p): chosen.append(p)
rows=[]
for i,p in enumerate(chosen,1):
    start=actors.spawn_actor_from_class(unreal.PlayerStart,p,unreal.Rotator(yaw=math.degrees(math.atan2(-1500-p.y,-p.x))))
    start.set_actor_label(f'Arena_Spawn_{i:02}')
    start.set_folder_path('Gameplay/Spawns')
    start.set_editor_property('tags',['ArenaSpawn'])
    assert area.contains_location(p)
    rows.append([round(p.x,1),round(p.y,1),round(p.z,1)])
assert not any(a.get_actor_label()=='LAN_Test_SpawnPlatform' for a in actors.get_all_level_actors())
assert level.save_current_level()
(ROOT/'Saved/arena_setup.json').write_text(json.dumps({'polygon':POLYGON,'spawns':rows,'capsule':[r,hh],'candidates':len(candidates)},indent=2))
unreal.EditorLevelLibrary.set_level_viewport_camera_info(unreal.Vector(0,2000,27000),unreal.Rotator(pitch=-89.9,yaw=0,roll=0))
actors.set_selected_level_actors([area])
# [AI] 끝

# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
import unreal,time,json,traceback
from pathlib import Path
# Run in a fresh PostApo_Rifle_Test PIE session; Stop restores all runtime fixture changes.
report_dir=Path(unreal.Paths.project_saved_dir())/'LANPrototype'
report_dir.mkdir(parents=True,exist_ok=True)
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world();pc=unreal.GameplayStatics.get_player_controller(w,0);pawn=unreal.GameplayStatics.get_player_character(w,0)
assert pawn
assert pawn.get_editor_property('Ammo')>0,'Start a fresh PIE session before testing'
metal=unreal.load_asset('/Game/Game/Weapons/Impacts/M_Impact_Metal');wood=unreal.load_asset('/Game/Game/Weapons/Impacts/M_Impact_Wood')
pawn.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_FLYING)
pawn.set_actor_location(unreal.Vector(0,0,20000),False,True);pc.set_control_rotation(unreal.Rotator(0,0,0))
wall=next((a for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.StaticMeshActor) if a.get_actor_location().z>19000 and a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name()=='Cube'),None) or next(a for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.StaticMeshActor) if a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name().startswith('SM_MetalPlate'))
comp=wall.static_mesh_component
comp.set_mobility(unreal.ComponentMobility.MOVABLE)
comp.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
wall.set_actor_location(unreal.Vector(250,0,20060),False,True)
wall.set_actor_rotation(unreal.Rotator(0,0,0),True)
wall.set_actor_scale3d(unreal.Vector(.2,4,4))
comp.set_collision_profile_name('BlockAll')
comp.set_material(0,unreal.load_asset('/Game/Assets/Environment/PostApo/Materials/MI_MetalPlates_01'))
impact_test={'phase':0,'time':time.perf_counter(),'rows':[]}
def impacts(): return [c for c in comp.get_children_components(True) if isinstance(c,unreal.DecalComponent)]
def tick_impacts(dt):
 try:
  elapsed=time.perf_counter()-impact_test['time'];phase=impact_test['phase']
  if elapsed<1: return
  if phase==0:
   d=unreal.RifleImpactLibrary.spawn_rifle_impact(pawn,metal,wood)
   assert d,'Metal trace failed'
   assert d.get_decal_material().get_editor_property('parent')==metal
   impact_test['rows'].append({'metal':True})
   comp.set_material(0,unreal.load_asset('/Game/Assets/Environment/PostApo/Materials/MI_Planks'))
  elif phase==1:
   d=unreal.RifleImpactLibrary.spawn_rifle_impact(pawn,metal,wood)
   assert d and d.get_decal_material().get_editor_property('parent')==wood,'Wood trace failed'
   impact_test['rows'].append({'wood':True})
   comp.set_material(0,unreal.load_asset('/Engine/BasicShapes/BasicShapeMaterial'))
  elif phase==2:
   assert unreal.RifleImpactLibrary.spawn_rifle_impact(pawn,metal,wood) is None,'Unknown surface should not spawn'
   impact_test['rows'].append({'unknown_skipped':True})
   comp.set_material(0,unreal.load_asset('/Game/Assets/Environment/PostApo/Materials/MI_MetalPlates_01'))
   impact_test['before']=len(impacts());impact_test['ammo_before']=pawn.get_editor_property('Ammo')
   unreal.SystemLibrary.execute_console_command(w,'Input.+key LeftMouseButton',pc)
  elif phase==3:
   pc.set_control_rotation(unreal.Rotator(0,0,0))
   if elapsed<5: return
   unreal.SystemLibrary.execute_console_command(w,'Input.-key LeftMouseButton',pc)
   count=len(impacts())-impact_test['before']
   assert pawn.get_editor_property('Ammo')==0
   assert count==impact_test['ammo_before'],'Shot/decal mismatch: '+str(count)
   impact_test['rows'].append({'shots':impact_test['ammo_before'],'decals':count,'ammo':0})
   impact_test['empty_before']=len(impacts())
   unreal.SystemLibrary.execute_console_command(w,'Input.+key LeftMouseButton',pc)
  elif phase==4:
   unreal.SystemLibrary.execute_console_command(w,'Input.-key LeftMouseButton',pc)
   assert len(impacts())==impact_test['empty_before'],'Empty gun spawned decal'
   impact_test['rows'].append({'empty_no_impact':True})
  elif phase==5:
   if elapsed<13: return
   assert len(impacts())==0,'Decals did not expire'
   assert unreal.SystemLibrary.is_valid(wall),'Fade destroyed wall'
   impact_test['rows'].append({'expired':True,'wall_alive':True})
   (report_dir/'impact_test.json').write_text(json.dumps(impact_test['rows'],indent=2))
   unreal.unregister_slate_post_tick_callback(impact_handle)
   return
  (report_dir/'impact_test_progress.json').write_text(json.dumps(impact_test['rows'],indent=2))
  impact_test['phase']+=1;impact_test['time']=time.perf_counter()
 except:
  unreal.SystemLibrary.execute_console_command(w,'Input.-key LeftMouseButton',pc)
  (report_dir/'impact_test_error.txt').write_text(traceback.format_exc())
  unreal.unregister_slate_post_tick_callback(impact_handle)
impact_handle=unreal.register_slate_post_tick_callback(tick_impacts)
# [AI] 끝

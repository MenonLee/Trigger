"""Run with `py .../Tools/TestRiflePerspective.py` in test-map PIE; stop PIE afterwards."""
import unreal, time, json, traceback
from pathlib import Path
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
p=unreal.GameplayStatics.get_player_character(w,0)
assert p, 'Start PIE first'
pc=unreal.GameplayStatics.get_player_controller(w,0)
body=p.mesh
components={c.get_name():c for c in p.get_components_by_class(unreal.SceneComponent)}
cam=p.get_component_by_class(unreal.CameraComponent)
arms=components['Hands'];gun=components['SKM_Weapon'];third=components['ThirdPersonWeapon']
original=gun.skeletal_mesh_asset
origin=p.get_actor_transform();rotation=pc.get_control_rotation()
move=p.get_component_by_class(unreal.CharacterMovementComponent)
wall=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.StaticMeshActor) if a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name().startswith('SM_MetalPlate'))
c=wall.static_mesh_component;c.set_mobility(unreal.ComponentMobility.MOVABLE);c.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
wall.set_actor_location(unreal.Vector(0,0,20000),False,True);wall.set_actor_rotation(unreal.Rotator(),True);wall.set_actor_scale3d(unreal.Vector(400,400,1));c.set_collision_profile_name('BlockAll')
p.set_actor_location(unreal.Vector(0,0,20150),False,True);pc.set_control_rotation(unreal.Rotator())
out=Path(unreal.Paths.project_saved_dir())/'LANPrototype/aim_movement_test.json'
s={'phase':0,'t':time.perf_counter(),'checks':[],'poses':{}}

def key(k,down):
 unreal.SystemLibrary.execute_console_command(w,'Input.'+('+' if down else '-')+'key '+k,pc)

def check(ok,label):
 assert ok,label
 s['checks'].append(label)

def finish(error=None):
 for k in ['W','A','S','D','LeftShift','RightMouseButton']:key(k,False)
 if p.get_editor_property('bThirdPerson'):p.toggle_perspective()
 move.stop_movement_immediately();p.set_actor_transform(origin,False,True);pc.set_control_rotation(rotation)
 out.write_text(json.dumps({'checks':s['checks'],'poses':s['poses'],'error':error},indent=2))
 unreal.unregister_slate_post_tick_callback(handle)

def tick(dt):
 try:
  if time.perf_counter()-s['t']<1:return
  phase=s['phase']
  if phase==0:
   p.toggle_perspective();key('RightMouseButton',True);key('W',True)
  elif phase in [1,2,3,4]:
   direction=['W','A','S','D'][phase-1]
   check(p.get_editor_property('bAiming') and p.get_editor_property('ADS'),direction+' ADS active')
   check(cam.field_of_view<75,direction+' zoom preserved')
   check(move.max_walk_speed==300 and abs(p.get_velocity().length()-300)<1,direction+' aim speed 300')
   check(arms.get_editor_property('hidden_in_game'),direction+' first person arms hidden')
   s['poses'][direction]={name:str(body.get_socket_transform(name,unreal.RelativeTransformSpace.RTS_COMPONENT)) for name in ['pelvis','spine_03','foot_l','hand_r']}
   key(direction,False)
   if phase<4:key(['W','A','S','D'][phase],True)
   else:key('W',True);key('LeftShift',True)
  elif phase==5:
   check(not p.get_editor_property('bAiming') and not p.get_editor_property('ADS'),'Sprint cancels ADS while RMB held')
   check(cam.field_of_view>89 and move.max_walk_speed==960,'Sprint restores FOV and speed')
   key('RightMouseButton',False)
  elif phase==6:key('RightMouseButton',True)
  elif phase==7:
   check(not p.get_editor_property('bAiming') and cam.field_of_view>89,'Cannot ADS while sprint held')
   key('RightMouseButton',False);key('LeftShift',False)
  elif phase==8:
   check(move.max_walk_speed==600,'Sprint release restores normal speed')
   key('RightMouseButton',True)
  elif phase==9:
   check(p.get_editor_property('bAiming') and move.max_walk_speed==300,'Re-enter ADS after sprint')
   p.toggle_perspective()
  elif phase==10:
   check(not arms.get_editor_property('hidden_in_game') and cam.field_of_view<75,'First person retains ADS')
   key('RightMouseButton',False)
  elif phase==11:
   check(move.max_walk_speed==600 and cam.field_of_view>89,'ADS release restores speed and FOV')
   finish();return
  s['phase']+=1;s['t']=time.perf_counter()
 except:finish(traceback.format_exc())
handle=unreal.register_slate_post_tick_callback(tick)

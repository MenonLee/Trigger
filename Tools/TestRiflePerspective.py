# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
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
out=Path(unreal.Paths.project_saved_dir())/'LANPrototype/perspective_test.json'
s={'phase':0,'t':time.perf_counter(),'checks':[],'air':False,'leg':[],'jump_steps':[]}
def key(k,down):
 # Forced key input repeats IE_Pressed every frame; use the bound method for this toggle.
 if k=='V':
  if down:p.toggle_perspective()
 else:unreal.SystemLibrary.execute_console_command(w,'Input.'+('+' if down else '-')+'key '+k,pc)
def check(ok,label):
 assert ok,label
 s['checks'].append(label)
def check_grip(label):
 source_r=arms.get_socket_transform('hand_r',unreal.RelativeTransformSpace.RTS_COMPONENT)
 source_l=arms.get_socket_transform('hand_l',unreal.RelativeTransformSpace.RTS_COMPONENT)
 relative=unreal.MathLibrary.make_relative_transform(source_l,source_r)
 body_r=body.get_socket_transform('hand_r',unreal.RelativeTransformSpace.RTS_COMPONENT)
 body_l=body.get_socket_transform('hand_l',unreal.RelativeTransformSpace.RTS_COMPONENT)
 expected=unreal.MathLibrary.transform_location(body_r,relative.translation)
 error=(expected-body_l.translation).length()
 check(error<4,label+' grip error: '+str(round(error,2))+' cm')

def finish(error=None):
 for k in ['V','W','LeftShift','SpaceBar','LeftMouseButton','RightMouseButton','R']:key(k,False)
 if p.get_editor_property('bThirdPerson'):p.toggle_perspective()
 move.stop_movement_immediately();p.set_actor_transform(origin,False,True);pc.set_control_rotation(rotation)
 out.write_text(json.dumps({'checks':s['checks'],'error':error,'jump_steps':s['jump_steps']},indent=2))
 unreal.unregister_slate_post_tick_callback(handle)
def tick(dt):
 try:
  elapsed=time.perf_counter()-s['t'];phase=s['phase']
  if phase==0:
   if elapsed<1:return
   check(not p.get_editor_property('bThirdPerson') and body.get_editor_property('owner_no_see'),'Initial first-person visibility')
   s['camera']=cam.get_editor_property('relative_location');s['ammo']=p.get_editor_property('Ammo')
   key('V',True)
  elif phase==1:
   if elapsed<.3:return
   key('V',False)
   check(p.get_editor_property('bThirdPerson') and cam.get_attach_parent().get_name()=='ThirdPersonBoom','Toggle switches camera to spring arm')
   check(not body.get_editor_property('owner_no_see') and arms.get_editor_property('hidden_in_game'),'Third-person body visible and first-person arms hidden')
   check(gun.skeletal_mesh_asset==original and third.skeletal_mesh_asset==original,'Toggle preserves rifle mesh')
   for name in ['Hands','SKM_Weapon','Gloves']:
    components[name].set_visibility(True)
    check(components[name].get_editor_property('hidden_in_game'),name+' stays hidden after equip visibility callback')
   check_grip('Idle')
   key('LeftMouseButton',True)
  elif phase==2:
   if elapsed<.5:return
   key('LeftMouseButton',False)
   check(p.get_editor_property('Ammo')<s['ammo']-1,'Automatic fire in third person')
   s['reload_pressed']=False
  elif phase==3:
   if elapsed>.3 and not s['reload_pressed']:
    key('R',True);s['reload_pressed']=True
   if elapsed>.7:key('R',False)
   if elapsed<4:return
   check(p.get_editor_property('Ammo')==30,'Reload in third person')
   check_grip('After reload')
   key('W',True);key('LeftShift',True)
  elif phase==4:
   root=body.get_socket_transform('root',unreal.RelativeTransformSpace.RTS_COMPONENT).translation
   pelvis=body.get_socket_transform('pelvis',unreal.RelativeTransformSpace.RTS_COMPONENT).translation
   assert root.length()<1, 'Locomotion root moved away from capsule'
   assert (pelvis.x**2+pelvis.y**2)**.5<50, 'Body drifted away from capsule'
   s['leg'].append(str(body.get_socket_transform('foot_l',unreal.RelativeTransformSpace.RTS_COMPONENT)))
   if elapsed<4:return
   check_grip('Sprint')
   check(move.max_walk_speed==720 and abs(p.get_velocity().length()-720)<1,'Third-person sprint capped at 720')
   check(len(set(s['leg']))>2,'Full-body legs animate while moving')
   key('SpaceBar',True)
  elif phase==5:
   foot=body.get_socket_transform('foot_l',unreal.RelativeTransformSpace.RTS_COMPONENT).translation
   if 'last_foot' in s and .2<elapsed<.5:
    interval=elapsed-s['last_foot_time']
    if 0<interval<.05:s['jump_steps'].append((foot-s['last_foot']).length())
   s['last_foot']=foot;s['last_foot_time']=elapsed
   if elapsed>.15:key('SpaceBar',False)
   if move.is_falling():s['air']=True
   if elapsed<1 or move.is_falling():
    assert elapsed<8,'Jump did not land'
    return
   check(s['air'],'Third-person jump and landing')
   check(bool(s['jump_steps']) and max(s['jump_steps'])<15,'Jump-to-fall transition has no single-frame snap')
   key('W',False);key('LeftShift',False);key('RightMouseButton',True)
  elif phase==6:
   if elapsed<1:return
   check_grip('ADS')
   check(cam.field_of_view<75,'ADS works in third person')
   key('V',True)
  elif phase==7:
   if elapsed<.3:return
   key('V',False)
   check(not p.get_editor_property('bThirdPerson') and arms.is_visible() and not arms.get_editor_property('hidden_in_game') and body.get_editor_property('owner_no_see'),'Toggle restores first-person visibility during ADS')
   check(cam.get_attach_parent()==p.capsule_component and cam.get_editor_property('relative_location')==s['camera'],'Original camera attachment and position restored')
   key('RightMouseButton',False)
  elif phase==8:
   if elapsed<1:return
   check(abs(cam.field_of_view-90)<1,'ADS exit restores FOV')
   finish();return
  s['phase']+=1;s['t']=time.perf_counter()
 except:finish(traceback.format_exc())
handle=unreal.register_slate_post_tick_callback(tick)
# [AI] 끝

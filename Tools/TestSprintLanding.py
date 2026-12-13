# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
import unreal,time,json,traceback
from pathlib import Path
# Run in PostApo_Rifle_Test PIE. Stop PIE restores the temporary platform.
out=Path(unreal.Paths.project_saved_dir())/'LANPrototype/sprint_land_test.json'
w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
pc=unreal.GameplayStatics.get_player_controller(w,0)
pawn=unreal.GameplayStatics.get_player_character(w,0)
assert pawn,'Start PIE with a player'
origin=pawn.get_actor_transform();rotation=pc.get_control_rotation()
move=pawn.get_component_by_class(unreal.CharacterMovementComponent)
anim=next(c.get_anim_instance() for c in pawn.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_anim_instance() and c.get_anim_instance().get_class().get_name()=='FirstPerson_AnimBP_C')
wall=next(a for a in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.StaticMeshActor) if a.static_mesh_component.static_mesh and a.static_mesh_component.static_mesh.get_name().startswith('SM_MetalPlate'))
c=wall.static_mesh_component;c.set_mobility(unreal.ComponentMobility.MOVABLE);c.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
wall.set_actor_location(unreal.Vector(0,0,20000),False,True);wall.set_actor_rotation(unreal.Rotator(0,0,0),True);wall.set_actor_scale3d(unreal.Vector(400,400,1));c.set_collision_profile_name('BlockAll')
pawn.set_actor_location(unreal.Vector(0,0,20150),False,True);pc.set_control_rotation(unreal.Rotator(0,0,0))
data={'phase':0,'t':time.perf_counter(),'air':False,'rows':[],'samples':[]}
def key(k,down): unreal.SystemLibrary.execute_console_command(w,'Input.'+('+' if down else '-')+'key '+k,pc)
def finish(error=None):
 for k in ['W','LeftShift','SpaceBar']: key(k,False)
 move.stop_movement_immediately();pawn.set_actor_transform(origin,False,True);pc.set_control_rotation(rotation)
 out.write_text(json.dumps({'rows':data['rows'],'samples':data['samples'],'error':error},indent=2))
 unreal.unregister_slate_post_tick_callback(handle)
def tick(dt):
 try:
  now=time.perf_counter();elapsed=now-data['t'];phase=data['phase']
  if phase==0:
   if elapsed<1:return
   key('W',True);key('LeftShift',True)
  elif phase==1:
   if elapsed<1:return
   assert move.max_walk_speed==720
   key('SpaceBar',True);data['air']=False;data['land']=None
  elif phase in [2,4]:
   if elapsed>.12:key('SpaceBar',False)
   air=move.is_falling();state='movement';speed=anim.get_editor_property('Speed')
   data['samples'].append([phase,round(elapsed,3),air,state,round(speed)])
   if air:data['air']=True
   if phase==4 and air and elapsed>.2:key('LeftShift',False)
   if data['air'] and not air:
    if data['land'] is None:data['land']=now
    if now-data['land']>.15:
     delay=now-data['land'];data['rows'].append({'sprint_held':phase==2,'sample_time_after_landing':delay,'speed':speed,'max_speed':move.max_walk_speed})
     assert move.max_walk_speed==(720 if phase==2 else 500)
     assert abs(speed-move.max_walk_speed)<1
     if phase==4:finish();return
     data['phase']=3;data['t']=now;return
   assert elapsed<8,'Jump/landing did not complete'
   return
  elif phase==3:
   if elapsed<1:return
   key('SpaceBar',True);data['air']=False;data['land']=None
  data['phase']+=1;data['t']=now
 except:finish(traceback.format_exc())
handle=unreal.register_slate_post_tick_callback(tick)
# [AI] 끝

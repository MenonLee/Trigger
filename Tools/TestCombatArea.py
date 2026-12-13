# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run in two-player listen-server PIE; stop PIE after the test to discard teleports."""
import unreal, json, traceback
from pathlib import Path
worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
server=next(w for w in worlds if unreal.GameplayStatics.get_game_mode(w))
client=next(w for w in worlds if not unreal.GameplayStatics.get_game_mode(w))
host_pc=unreal.GameplayStatics.get_player_controller(server,0)
client_pc=unreal.GameplayStatics.get_player_controller(client,0)
guest=next(p for p in unreal.GameplayStatics.get_all_actors_of_class(server,unreal.RifleViewCharacter) if p.get_controller() and p!=host_pc.get_controlled_pawn())
guest_pc=guest.get_controller()
area=unreal.GameplayStatics.get_all_actors_of_class(server,unreal.TriggerCombatArea)[0]
starts=unreal.GameplayStatics.get_all_actors_of_class(server,unreal.PlayerStart)
out=Path(unreal.Paths.project_saved_dir())/'arena_test.json'
result={'checks':[],'error':None,'complete':False}
def check(ok,label):
    assert ok,label
    result['checks'].append(label)
    out.write_text(json.dumps(result,indent=2))
def prop(obj,key): return obj.get_editor_property(key)
def move(p,pos):
    p.character_movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    p.character_movement.stop_movement_immediately()
    p.set_actor_location(pos,False,True)
def now(): return unreal.GameplayStatics.get_game_state(server).get_server_world_time_seconds()
def steps():
    yield 4
    check(len(starts)==12 and all(area.contains_location(s.get_actor_location()) for s in starts),'12 spawn points inside combat area')
    check(not any(a.get_actor_label()=='LAN_Test_SpawnPlatform' for a in unreal.GameplayStatics.get_all_actors_of_class(server,unreal.Actor)),'Temporary platform absent')
    host=host_pc.get_controlled_pawn()
    # Keep host clear of the spawn being checked.
    move(host,unreal.Vector(0,0,3000))
    for i,start in enumerate(starts):
        pos=start.get_actor_location()
        move(guest,pos)
        guest.character_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield .7
        actual=guest.get_actor_location()
        check(abs(actual.z-pos.z)<80 and (actual-pos).length()<100 and not guest.character_movement.is_falling(),f'Spawn {i+1}: settles on ground without obstruction')
    inside=starts[0].get_actor_location()
    outside=unreal.Vector(30000,0,1200)
    state=prop(guest_pc,'player_state'); kills=prop(state,'score'); deaths=prop(state,'Deaths')
    move(guest,outside)
    yield .5
    deadline=prop(guest,'OutOfBoundsDeadline')
    check(3<deadline-now()<=4,'Server starts four-second exit timer')
    check(abs(prop(client_pc.get_controlled_pawn(),'OutOfBoundsDeadline')-deadline)<.05,'Owning client receives same deadline')
    yield 1
    move(guest,inside)
    yield .5
    check(prop(guest,'OutOfBoundsDeadline')==0 and prop(client_pc.get_controlled_pawn(),'OutOfBoundsDeadline')==0,'Reentry cancels server and client warning')
    yield 4
    check(prop(guest,'Health')==100,'Cancelled timer does not kill player')
    move(guest,outside)
    yield .5
    deadline=prop(guest,'OutOfBoundsDeadline')
    check(3<deadline-now()<=4,'Second exit gets a fresh four seconds')
    yield 2.5
    check(prop(guest,'Health')==100 and now()<deadline,'Player survives before deadline')
    yield 1.5
    check(prop(guest,'Health')==0,'Server kills player after four seconds outside')
    check(prop(client_pc.get_controlled_pawn(),'Health')==0,'Death reaches owning client')
    check(prop(state,'score')==kills and prop(state,'Deaths')==deaths+1,'Environmental death increments deaths without awarding a kill')
    yield 3.5
    new=guest_pc.get_controlled_pawn()
    check(new and new!=guest and prop(new,'Health')==100 and area.contains_location(new.get_actor_location()),'Respawn returns player alive inside combat area')
    check(prop(client_pc.get_controlled_pawn(),'OutOfBoundsDeadline')==0,'Respawn has no stale warning')
sequence=steps(); remaining=.2
def tick(dt):
    global remaining
    remaining-=dt
    if remaining>0:return
    try:remaining=next(sequence)
    except StopIteration:
        result['complete']=True;out.write_text(json.dumps(result,indent=2));unreal.unregister_slate_post_tick_callback(handle)
    except Exception:
        result['error']=traceback.format_exc();out.write_text(json.dumps(result,indent=2));unreal.log_error(result['error']);unreal.unregister_slate_post_tick_callback(handle)
handle=unreal.register_slate_post_tick_callback(tick)
# [AI] 끝

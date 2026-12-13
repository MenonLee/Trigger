# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run in a fresh two-player combat-mode PIE; modifies runtime state only."""
import json
import traceback
from pathlib import Path
import unreal

out = Path(unreal.Paths.project_saved_dir()) / "LANPrototype/match_lifecycle_test.json"
out.parent.mkdir(parents=True, exist_ok=True)
result = {"checks": [], "error": None}
def prop(obj, name): return obj.get_editor_property(name)
def check(ok, text):
    assert ok, text
    result["checks"].append(text)
    out.write_text(json.dumps(result, indent=2))
def worlds():
    ws = unreal.EditorLevelLibrary.get_pie_worlds(False)
    return next(w for w in ws if unreal.GameplayStatics.get_game_mode(w)), next(w for w in ws if not unreal.GameplayStatics.get_game_mode(w))
def steps():
    server, client = worlds()
    state = unreal.GameplayStatics.get_game_state(server)
    remote = unreal.GameplayStatics.get_game_state(client)
    host = unreal.GameplayStatics.get_player_controller(server,0)
    guest = unreal.GameplayStatics.get_player_controller(client,0)
    victim = next(p for p in unreal.GameplayStatics.get_all_actors_of_class(server,unreal.RifleViewCharacter) if p.get_controller() != host)
    guest_server = victim.get_controller()
    host_ps = prop(host,"player_state")
    limit=prop(state,"KillLimit")
    check(limit>=2,"Room has a valid kill target")
    yield 4
    check(prop(state,"Phase")==unreal.TriggerMatchPhase.PLAYING and prop(remote,"Phase")==unreal.TriggerMatchPhase.PLAYING,"Playing phase replicated")
    remote_victim = guest.get_controlled_pawn()
    unreal.GameplayStatics.apply_damage(victim,100,host,host.get_controlled_pawn(),unreal.DamageType)
    yield .7
    check(prop(victim,"Health")==0 and prop(remote_victim,"Health")==0,"Death replicated")
    check(victim.mesh.is_simulating_physics() and remote_victim.mesh.is_simulating_physics(),"Server and client ragdolls simulate")
    check(not prop(victim,"hidden") and not prop(remote_victim,"hidden"),"Dead bodies remain visible")
    check(prop(host_ps,"score")==1,"One kill awarded")
    check(prop(prop(guest_server,"player_state"),"Deaths")==1,"Death count recorded")
    unreal.GameplayStatics.apply_damage(victim,100,host,host.get_controlled_pawn(),unreal.DamageType)
    check(prop(host_ps,"score")==1,"Corpse cannot award duplicate kill")
    yield 3
    check(guest_server.get_controlled_pawn()!=victim and guest.get_controlled_pawn()!=remote_victim,"Both worlds possess respawned pawn")
    check(prop(guest_server.get_controlled_pawn(),"Health")==100,"Respawn restores health")
    check(unreal.SystemLibrary.is_valid(victim) and unreal.SystemLibrary.is_valid(remote_victim),"Corpse survives respawn")
    yield 7
    check(not unreal.SystemLibrary.is_valid(victim) and not unreal.SystemLibrary.is_valid(remote_victim),"Corpse removed on both worlds after retention time")
    for _ in range(limit-2):
        target=guest_server.get_controlled_pawn()
        unreal.GameplayStatics.apply_damage(target,100,host,host.get_controlled_pawn(),unreal.DamageType)
        yield 3.4
    check(prop(host_ps,"score")==limit-1,"Match continues below kill target")
    victim2 = guest_server.get_controlled_pawn()
    unreal.GameplayStatics.apply_damage(victim2,100,host,host.get_controlled_pawn(),unreal.DamageType)
    yield .7
    check(prop(state,"Phase")==unreal.TriggerMatchPhase.RESULTS and prop(remote,"Phase")==unreal.TriggerMatchPhase.RESULTS,"Kill limit ends match on both worlds")
    rows=prop(remote,"Results")
    check(len(rows)==2 and prop(rows[0],"Kills")==limit and prop(rows[1],"Deaths")==limit,"Final standings replicated and sorted")
    unreal.GameplayStatics.apply_damage(host.get_controlled_pawn(),100,guest_server,victim2,unreal.DamageType)
    check(prop(host.get_controlled_pawn(),"Health")==100,"Results block further damage")
    yield 4
    check(guest_server.get_controlled_pawn()==victim2,"Results prevent respawn")
    for _ in range(120):
        active=unreal.EditorLevelLibrary.get_pie_worlds(False)
        if len(active)==2 and all(isinstance(unreal.GameplayStatics.get_game_state(w),unreal.TriggerLobbyState) for w in active):break
        yield .25
    server,client=worlds()
    check(isinstance(unreal.GameplayStatics.get_game_state(server),unreal.TriggerLobbyState),"Server returned to lobby")
    check(isinstance(unreal.GameplayStatics.get_game_state(client),unreal.TriggerLobbyState),"Client returned to same lobby")
    check(len(prop(unreal.GameplayStatics.get_game_state(server),"player_array"))==2,"Both players retained in lobby")

sequence=steps()
wait={"seconds":0.0}
def tick(dt):
    wait["seconds"]-=dt
    if wait["seconds"]>0:return
    try: wait["seconds"]=next(sequence)
    except StopIteration:
        result["passed"]=True
        out.write_text(json.dumps(result,indent=2))
        unreal.unregister_slate_post_tick_callback(handle)
    except Exception:
        result["error"]=traceback.format_exc()
        out.write_text(json.dumps(result,indent=2))
        unreal.log_error(result["error"])
        unreal.unregister_slate_post_tick_callback(handle)
handle=unreal.register_slate_post_tick_callback(tick)
# [AI] 끝

# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run in two-player listen-server PIE. Stop PIE to discard test scores and players."""
import unreal,json,traceback,time
from pathlib import Path

def run():
    worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
    server=next(w for w in worlds if unreal.GameplayStatics.get_game_mode(w))
    client=next(w for w in worlds if not unreal.GameplayStatics.get_game_mode(w))
    pcs=[unreal.GameplayStatics.get_player_controller(w,0) for w in (server,client)]
    huds=[p.get_hud() for p in pcs]
    result={'checks':[],'error':None}
    out=Path(unreal.Paths.project_saved_dir())/'ScoreboardTest.json'
    def check(value,label):
        assert value,label
        result['checks'].append(label)
    def key(pc,pressed):
        unreal.SystemLibrary.execute_console_command(pc.get_world(),'Input.'+('+' if pressed else '-')+'key Tab',pc)
    def steps():
        yield 5
        huds[:]=[p.get_hud() for p in pcs]
        check(all(isinstance(h,unreal.RifleHUD) for h in huds),'HUD exists on host and client')
        check(all(not h.is_scoreboard_visible() for h in huds),'Hidden initially')
        states=huds[0].get_scoreboard_players()
        check(len(states)==2,'Both participants listed')
        for i,p in enumerate(states):
            p.set_editor_property('score',float(8-i*5))
            p.set_editor_property('Deaths',2+i)
            p.force_net_update()
        yield 2
        for h in huds:
            rows=h.get_scoreboard_players()
            check([p.get_editor_property('score') for p in rows]==[8,3],'Replicated kills sorted descending')
            check([p.get_editor_property('Deaths') for p in rows]==[2,3],'Replicated deaths match')
        for pc in pcs:key(pc,True)
        yield .5
        check(all(h.is_scoreboard_visible() for h in huds),'Tab opens both local scoreboards')
        pcs[0].get_controlled_pawn().set_editor_property('Health',0)
        check(huds[0].is_scoreboard_visible(),'Visible while dead')
        pcs[0].get_controlled_pawn().set_editor_property('Health',100)
        pcs[0].set_editor_property('show_mouse_cursor',True)
        check(not huds[0].is_scoreboard_visible(),'Hidden behind menu input')
        pcs[0].set_editor_property('show_mouse_cursor',False)
        for pc in pcs:key(pc,False)
        yield .5
        check(all(not h.is_scoreboard_visible() for h in huds),'Release closes scoreboard')
        for p in states:p.set_editor_property('score',8.0);p.force_net_update()
        yield 2
        for h in huds:
            ids=[p.get_editor_property('player_id') for p in h.get_scoreboard_players()]
            check(ids==sorted(ids),'Equal score order stable')
        for pc in pcs:key(pc,True)
        yield 1
        check(all(h.is_scoreboard_visible() for h in huds),'Reopens after release')
        yield 15
    flow=steps();state={'next':time.monotonic()}
    def tick(dt):
        if time.monotonic()<state['next']:return
        try:state['next']=time.monotonic()+next(flow);return
        except StopIteration:pass
        except Exception:result['error']=traceback.format_exc()
        for pc in pcs:key(pc,False)
        out.write_text(json.dumps(result,indent=2))
        unreal.unregister_slate_post_tick_callback(handle)
    handle=unreal.register_slate_post_tick_callback(tick)
run()
# [AI] 끝

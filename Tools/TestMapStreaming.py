# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Inspect streaming pressure at all arena spawns; writes stats to the Unreal log.
Run with one-player PIE stopped. Does not save the map. Stop PIE to finish.
"""
import unreal,json
from pathlib import Path

def run():
    root=Path(unreal.Paths.project_dir())
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert not unreal.EditorLevelLibrary.get_pie_worlds(False)
    assert level.load_level('/Game/Game/Maps/PostApo_Rifle_Test')
    level.editor_request_begin_play()
    data={'remaining':15,'index':0,'started':False,'sample':False,'views':[]}
    world=pc=pawn=None
    starts=[]
    def tick(dt):
        nonlocal world,pc,pawn,starts
        data['remaining']-=dt
        if data['remaining']>0:return
        if not data['started']:
            worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
            if not worlds:return
            assert len(worlds)==1
            world=worlds[0];pc=unreal.GameplayStatics.get_player_controller(world,0)
            if not pc or not pc.get_controlled_pawn():return
            pawn=pc.get_controlled_pawn()
            starts=sorted(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.PlayerStart),key=lambda a:a.get_actor_label())
            assert len(starts)==12
            data['pool']=unreal.SystemLibrary.get_console_variable_int_value('r.Streaming.PoolSize')
            assert data['pool']==1024,'High quality must load the project 1024 MB pool setting'
            unreal.SystemLibrary.execute_console_command(world,'r.ScreenPercentage 100',pc)
            unreal.SystemLibrary.execute_console_command(world,'stat streaming',pc)
            data['started']=True
        if data['sample']:
            name=starts[data['index']].get_actor_label()
            unreal.log('MAP_STREAM_SAMPLE '+name)
            unreal.SystemLibrary.execute_console_command(world,'stat dumpnonframe Streaming',pc)
            data['views'].append(name)
            data['viewport']=list(pc.get_viewport_size())
            data['index']+=1;data['sample']=False
            (root/'Saved/MapOptimization/streaming_test.json').write_text(json.dumps(data,indent=2))
            if data['index']==len(starts):
                unreal.unregister_slate_post_tick_callback(handle)
                return
        p=starts[data['index']]
        pawn.set_actor_location(p.get_actor_location(),False,True)
        pc.set_control_rotation(p.get_actor_rotation())
        data['remaining']=5;data['sample']=True
    def guarded(dt):
        try:tick(dt)
        except Exception:
            import traceback
            unreal.log_error(traceback.format_exc());unreal.unregister_slate_post_tick_callback(handle)
    handle=unreal.register_slate_post_tick_callback(guarded)
run()
# [AI] 끝

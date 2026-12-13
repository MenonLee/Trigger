# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run from editor console: py Tools/ProfileCombatMap.py before (or after).
Captures three fixed views using current quality, at 100% screen percentage with no FPS cap.
Does not save map or project settings. Stop PIE after completion.
"""
import unreal,json,sys
from pathlib import Path
def run():
    label=sys.argv[1] if len(sys.argv)>1 else 'before'
    assert label in ('before','after')
    root=Path(unreal.Paths.project_dir())
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not unreal.EditorLevelLibrary.get_pie_worlds(False):
        assert level.load_level('/Game/Game/Maps/PostApo_Rifle_Test')
    settings=unreal.get_default_object(unreal.load_class(None,'/Script/UnrealEd.LevelEditorPlaySettings'))
    assert settings.get_editor_property('PlayNumberOfClients')==1,'Use one-player Standalone PIE'
    if not unreal.EditorLevelLibrary.get_pie_worlds(False):level.editor_request_begin_play()
    views=[('street',unreal.Vector(8500,4500,170),unreal.Rotator(yaw=180)),('town',unreal.Vector(-4000,-7000,500),unreal.Rotator(yaw=55)),('overview',unreal.Vector(0,2000,5000),unreal.Rotator(pitch=-50,yaw=0))]
    state={'phase':'boot','remaining':2,'view':0}
    world=pc=pawn=None
    old={}
    def command(s):unreal.SystemLibrary.execute_console_command(world,s,pc)
    def tick(dt):
        nonlocal world,pc,pawn,old
        state['remaining']-=dt
        if state['remaining']>0:return
        if state['phase']=='boot':
            worlds=unreal.EditorLevelLibrary.get_pie_worlds(False)
            if not worlds:return
            world=worlds[0];pc=unreal.GameplayStatics.get_player_controller(world,0)
            if not pc or not pc.get_controlled_pawn():return
            old={n:unreal.SystemLibrary.get_console_variable_float_value(n) for n in ['r.ScreenPercentage','t.MaxFPS','r.VSync','r.GPUCsvStatsEnabled']}
            for c in ['r.ScreenPercentage 100','t.MaxFPS 0','r.VSync 0','r.GPUCsvStatsEnabled 1']:command(c)
            metadata={n:unreal.SystemLibrary.get_console_variable_float_value(n) for n in ['sg.ViewDistanceQuality','sg.ShadowQuality','sg.GlobalIlluminationQuality','sg.ReflectionQuality','sg.TextureQuality','sg.EffectsQuality','r.Streaming.PoolSize','r.ScreenPercentage']}
            metadata['viewport']=list(pc.get_viewport_size())
            (root/f'Saved/map_profile_{label}_settings.json').write_text(json.dumps(metadata,indent=2))
            pawn=pc.get_controlled_pawn()
            state['pawn_transform']=pawn.get_actor_transform()
            state['rotation']=pc.get_control_rotation()
            pawn.character_movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
            pawn.character_movement.stop_movement_immediately()

            state['phase']='move'
        if state['phase']=='move':
            name,pos,rot=views[state['view']]
            pawn.set_actor_location(pos,False,True);pc.set_control_rotation(rot)
            state['phase']='capture';state['remaining']=12
            (root/'Saved/map_profile_status.json').write_text(json.dumps({'label':label,'view':name,'phase':'warming'}))
        elif state['phase']=='capture':
            name=views[state['view']][0]
            command(f'csvprofile STARTFILE=Map_{label}_{name}.csv');command('csvprofile START')
            state['phase']='stop';state['remaining']=10
            (root/'Saved/map_profile_status.json').write_text(json.dumps({'label':label,'view':name,'phase':'capturing'}))
        elif state['phase']=='stop':
            command('csvprofile STOP');command('ListTextures')
            state['view']+=1
            if state['view']<len(views):state['phase']='move';state['remaining']=3
            else:
                for n,v in old.items():command(f'{n} {v}')

                pawn.set_actor_transform(state['pawn_transform'],False,True)
                pc.set_control_rotation(state['rotation'])
                pawn.character_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                (root/'Saved/map_profile_status.json').write_text(json.dumps({'label':label,'phase':'complete','views':3}))
                unreal.unregister_slate_post_tick_callback(handle)
    def guarded_tick(dt):
        try:tick(dt)
        except Exception:
            import traceback
            unreal.log_error(traceback.format_exc())
            unreal.unregister_slate_post_tick_callback(handle)
    handle=unreal.register_slate_post_tick_callback(guarded_tick)

run()
# [AI] 끝

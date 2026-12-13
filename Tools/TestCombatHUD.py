# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run in fresh PIE with `py .../Tools/TestCombatHUD.py`; inspect HUD during the ADS phase."""
import unreal, time, json, traceback
from pathlib import Path
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
p = unreal.GameplayStatics.get_player_character(w, 0)
assert p, 'Start PIE first'
pc = unreal.GameplayStatics.get_player_controller(w, 0)
ammo_widget = next(c for c in p.get_components_by_class(unreal.SceneComponent) if c.get_name() == 'AmmoWidget')
assert pc.get_hud().get_class().get_name() == 'RifleHUD'
assert unreal.load_asset('/Game/Game/UI/M_AK47_Icon'), 'Generated rifle icon material must exist'
assert ammo_widget.get_editor_property('hidden_in_game')
s = {'phase': 0, 't': time.perf_counter(), 'initial_ammo': p.get_editor_property('Ammo')}
out = Path(unreal.Paths.project_saved_dir()) / 'LANPrototype/combat_hud_test.json'
def command(value):
    unreal.SystemLibrary.execute_console_command(w, value, pc)
def finish(error=None):
    for value in ['Input.-key LeftMouseButton', 'Input.-key R', 'Input.-action IA_ADS']:
        command(value)
    out.write_text(json.dumps({'error': error, 'ammo': p.get_editor_property('Ammo'), 'floating_counter_hidden': ammo_widget.get_editor_property('hidden_in_game')}, indent=2))
    unreal.unregister_slate_post_tick_callback(handle)
def tick(dt):
    try:
        elapsed = time.perf_counter() - s['t']
        if s['phase'] == 0:
            command('Input.+key LeftMouseButton')
        elif s['phase'] == 1:
            if elapsed < .5: return
            command('Input.-key LeftMouseButton')
            assert p.get_editor_property('Ammo') < s['initial_ammo'], 'Ammo must update on firing'
            command('Input.+key R')
        elif s['phase'] == 2:
            if elapsed < .3: return
            command('Input.-key R')
        elif s['phase'] == 3:
            if elapsed < 4: return
            assert p.get_editor_property('Ammo') == 30, 'Reload must restore HUD ammo source'
            assert ammo_widget.get_editor_property('hidden_in_game'), 'Reload must not reveal floating counter'
            command('Input.+action IA_ADS 1')
        elif s['phase'] == 4:
            if elapsed < 12: return
            assert p.get_editor_property('bAiming')
            finish(); return
        s['phase'] += 1
        s['t'] = time.perf_counter()
    except Exception:
        finish(traceback.format_exc())
handle = unreal.register_slate_post_tick_callback(tick)
# [AI] 끝

# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run in fresh 2-player listen-server PIE. Uses real client RPCs, no saved map changes.
Stop PIE afterwards to discard the temporary test positions/wall.
"""
import json
import traceback
import unreal
from pathlib import Path

worlds = unreal.EditorLevelLibrary.get_pie_worlds(False)
server = next(w for w in worlds if unreal.GameplayStatics.get_game_mode(w))
client = next(w for w in worlds if not unreal.GameplayStatics.get_game_mode(w))
host_pc = unreal.GameplayStatics.get_player_controller(server, 0)
client_pc = unreal.GameplayStatics.get_player_controller(client, 0)
host = host_pc.get_controlled_pawn()
guest = client_pc.get_controlled_pawn()
assert isinstance(host, unreal.RifleViewCharacter) and isinstance(guest, unreal.RifleViewCharacter)
server_guest = next(p for p in unreal.GameplayStatics.get_all_actors_of_class(server, unreal.RifleViewCharacter) if p != host)
guest_pc_on_server = server_guest.get_controller()
out = Path(unreal.Paths.project_saved_dir()) / 'LANPrototype/combat_network_test.json'
result = {'checks': [], 'error': None}
host_state = host_pc.get_editor_property('player_state')
guest_state = guest_pc_on_server.get_editor_property('player_state')

def score(player_state):
    return player_state.get_editor_property('score')

def feed_entries(world):
    feeds = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.RifleKillFeed)
    return feeds[0].get_editor_property('Entries') if feeds else []

def prop(actor, name):
    return actor.get_editor_property(name)

def check(condition, label):
    assert condition, label
    result['checks'].append(label)
    out.write_text(json.dumps(result, indent=2))

def arrange():
    # Above the map, with movement frozen so terrain and gravity cannot change the aim during assertions.
    for actor, x in [(host_pc.get_controlled_pawn(), 0), (guest_pc_on_server.get_controlled_pawn(), 600)]:
        actor.character_movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        actor.set_actor_location(unreal.Vector(x, 0, 3000), False, True)
        actor.set_actor_rotation(unreal.Rotator(), True)

def aim_at(pc, target):
    pawn = pc.get_controlled_pawn()
    origin = pawn.get_actor_location() + unreal.Vector(-10, 0, 60)
    pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(origin, target.get_actor_location()))

def client_host():
    return next(p for p in unreal.GameplayStatics.get_all_actors_of_class(client, unreal.RifleViewCharacter)
                if p != client_pc.get_controlled_pawn() and p.get_editor_property('player_state'))

def shot(pc):
    world = server if pc == host_pc else client
    unreal.SystemLibrary.execute_console_command(world, 'Input.+key LeftMouseButton', pc)
    yield .04
    unreal.SystemLibrary.execute_console_command(world, 'Input.-key LeftMouseButton', pc)
    yield .3

def steps():
    check(host.has_authority() and not guest.has_authority(), 'Separate authority and client worlds')
    check(score(host_state) == 0 and score(guest_state) == 0 and not feed_entries(server), 'Match starts with zero kills and no fake feed')
    arrange()
    yield 1.5
    aim_at(client_pc, host)
    # Queue actual input: Python direct calls force RPCs local via GAllowActorScriptExecutionInEditor.
    yield from shot(client_pc)
    yield .6
    check(prop(host, 'Health') == 75, 'Client input hit: exactly 25 damage')
    check(prop(client_host(), 'Health') == 75, 'Victim health replicated to client')
    check(prop(server_guest, 'MagazineAmmo') == 29 and prop(guest, 'MagazineAmmo') == 29, 'Server ammunition replicated')
    before = prop(guest, 'Health')
    unreal.GameplayStatics.apply_damage(guest, 100, client_pc, guest, unreal.DamageType)
    yield .3
    check(prop(guest, 'Health') == before and prop(server_guest, 'Health') == before, 'Client-local damage cannot change health')

    aim_at(host_pc, server_guest)
    yield from shot(host_pc)
    yield .6
    check(prop(server_guest, 'Health') == 75 and prop(guest, 'Health') == 75, 'Host hit damages client and updates owning client health')
    check(score(host_state) == 0 and score(guest_state) == 0 and not feed_entries(server), 'Nonlethal hits do not award kills or add feed entries')

    wall = next(a for a in unreal.GameplayStatics.get_all_actors_of_class(server, unreal.StaticMeshActor)
                if a.static_mesh_component.static_mesh)
    wall.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    wall.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
    wall.static_mesh_component.set_collision_profile_name('BlockAll')
    wall.set_actor_location(unreal.Vector(300, 0, 3000), False, True)
    wall.set_actor_rotation(unreal.Rotator(), True)
    wall.set_actor_scale3d(unreal.Vector(1, 8, 8))
    aim_at(client_pc, host)
    yield from shot(client_pc)
    yield .5
    check(prop(host, 'Health') == 75, 'Wall blocks server damage trace')
    wall.set_actor_location(unreal.Vector(300, 0, 40000), False, True)

    unreal.SystemLibrary.execute_console_command(client, 'Input.+key R', client_pc)
    yield .04
    unreal.SystemLibrary.execute_console_command(client, 'Input.-key R', client_pc)
    yield .4
    check(prop(guest, 'bReloading') and prop(server_guest, 'bReloading'), 'Reload state replicated')
    old_ammo = prop(server_guest, 'MagazineAmmo')
    yield from shot(client_pc)
    yield .3
    check(prop(server_guest, 'MagazineAmmo') == old_ammo and prop(host, 'Health') == 75, 'Reload blocks firing and damage')
    yield 4
    check(prop(guest, 'MagazineAmmo') == 30 and not prop(guest, 'bReloading'), 'Reload completes on server and replenishes client magazine')

    for _ in range(3):
        aim_at(client_pc, host)
        yield from shot(client_pc)
        yield .3
    yield .3
    check(prop(host, 'Health') == 0 and prop(client_host(), 'Health') == 0, 'Client kills host; death replicated')
    check(score(guest_state) == 1 and score(client_pc.get_editor_property('player_state')) == 1, 'Killer score awarded once and replicated to owner')
    entries = feed_entries(client)
    check(len(entries) == 1 and entries[0].get_editor_property('KillerName') == guest_state.get_player_name()
          and entries[0].get_editor_property('VictimName') == host_state.get_player_name(), 'Real killer and victim names replicated in feed')
    unreal.GameplayStatics.apply_damage(host, 100, guest_pc_on_server, server_guest, unreal.DamageType)
    check(score(guest_state) == 1 and len(feed_entries(server)) == 1, 'Repeated damage on dead pawn cannot duplicate kill or feed')
    check(host.capsule_component.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION, 'Dead pawn gameplay capsule disabled')
    ammo = prop(host, 'MagazineAmmo')
    yield from shot(host_pc)
    yield .3
    check(prop(host, 'MagazineAmmo') == ammo, 'Dead pawn cannot fire')
    yield 3.3
    new_host = host_pc.get_controlled_pawn()
    check(new_host != host and prop(new_host, 'Health') == 100 and prop(new_host, 'MagazineAmmo') == 30,
          'Host respawns with a new pawn, full health and ammunition')
    check(new_host.get_actor_enable_collision(), 'Respawn restores collision')
    check(score(guest_state) == 1, 'Victim respawn preserves killer score')
    arrange()
    yield 1
    for _ in range(3):
        aim_at(host_pc, guest_pc_on_server.get_controlled_pawn())
        yield from shot(host_pc)
        yield .3
    yield .3
    check(prop(client_pc.get_controlled_pawn(), 'Health') == 0, 'Host kills client; owning client receives death')
    check(score(host_state) == 1 and score(client_host().get_editor_property('player_state')) == 1, 'Host kill score replicated to other client')
    check(len(feed_entries(server)) == 2 and len(feed_entries(client)) == 2, 'Both worlds receive the same two kill events')
    yield 3.5
    new_guest = client_pc.get_controlled_pawn()
    check(new_guest != guest and prop(new_guest, 'Health') == 100 and prop(new_guest, 'MagazineAmmo') == 30,
          'Client is possessed into a new healthy pawn after respawn')
    check(score(client_pc.get_editor_property('player_state')) == 1, 'Killer score survives own death and respawn')
    arrange()
    yield 1
    aim_at(client_pc, host_pc.get_controlled_pawn())
    unreal.SystemLibrary.execute_console_command(client, 'Input.+key LeftMouseButton', client_pc)
    yield .15
    unreal.SystemLibrary.execute_console_command(client, 'Input.-key LeftMouseButton', client_pc)
    yield .6
    check(prop(host_pc.get_controlled_pawn(), 'Health') < 100, 'Respawned client input still fires through the server')
    client_pc.set_control_rotation(unreal.Rotator(pitch=80, yaw=90))
    unreal.SystemLibrary.execute_console_command(client, 'Input.+key LeftMouseButton', client_pc)
    yield 5
    unreal.SystemLibrary.execute_console_command(client, 'Input.-key LeftMouseButton', client_pc)
    yield .4
    check(prop(new_guest, 'MagazineAmmo') == 0 and prop(guest_pc_on_server.get_controlled_pawn(), 'MagazineAmmo') == 0,
          'Automatic fire stops at an empty authoritative magazine')
    yield from shot(client_pc)
    check(prop(new_guest, 'MagazineAmmo') == 0, 'Empty magazine cannot fire or become negative')
    unreal.SystemLibrary.execute_console_command(client, 'Input.+key R', client_pc)
    yield .04
    unreal.SystemLibrary.execute_console_command(client, 'Input.-key R', client_pc)
    yield 6
    check(prop(new_guest, 'MagazineAmmo') == 30 and not prop(new_guest, 'bReloading'), 'Empty reload restores ammunition')
    now = unreal.GameplayStatics.get_game_state(client).get_server_world_time_seconds()
    check(all(now - e.get_editor_property('ServerTime') >= 8 for e in feed_entries(client)), 'Old feed timestamps expire after the HUD display interval')
    unreal.GameplayStatics.apply_damage(guest_pc_on_server.get_controlled_pawn(), 100, guest_pc_on_server,
                                       guest_pc_on_server.get_controlled_pawn(), unreal.DamageType)
    yield .5
    check(score(guest_state) == 1 and len(feed_entries(server)) == 2, 'Suicide does not award a kill or produce a rifle kill feed')

sequence = steps()
state = {'remaining': .5}

def tick(dt):
    state['remaining'] -= dt
    if state['remaining'] > 0:
        return
    try:
        state['remaining'] = next(sequence)
    except StopIteration:
        out.write_text(json.dumps(result, indent=2))
        unreal.log('Combat network test PASSED: ' + str(len(result['checks'])) + ' checks')
        unreal.unregister_slate_post_tick_callback(handle)
    except Exception:
        result['error'] = traceback.format_exc()
        out.write_text(json.dumps(result, indent=2))
        unreal.log_error(result['error'])
        unreal.unregister_slate_post_tick_callback(handle)

handle = unreal.register_slate_post_tick_callback(tick)
# [AI] 끝

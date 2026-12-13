# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Run once in Unreal Editor: py <project>/Tools/SetupMenu.py. Creates a separate menu map."""
import unreal
from pathlib import Path
import json

target = '/Game/Game/Maps/Trigger_Menu'
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if unreal.EditorAssetLibrary.does_asset_exist(target):
    world = unreal.EditorLoadingAndSavingUtils.load_map(target)
else:
    world = unreal.EditorLoadingAndSavingUtils.load_map('/Game/Game/Maps/PostApo_Rifle_Test')
    assert unreal.EditorLoadingAndSavingUtils.save_map(world, target)
    world = unreal.EditorLoadingAndSavingUtils.load_map(target)

world.get_world_settings().set_editor_property('default_game_mode', unreal.load_class(None, '/Script/Study02.TriggerMenuMode'))
for actor in actors.get_all_level_actors():
    if actor.get_actor_label().startswith('TriggerMenu_'):
        actors.destroy_actor(actor)

def camera(tag, position, look_at, fov):
    location = unreal.Vector(*position)
    rotation = unreal.MathLibrary.find_look_at_rotation(location, unreal.Vector(*look_at))
    cam = actors.spawn_actor_from_class(unreal.CameraActor, location, rotation)
    cam.set_actor_label('TriggerMenu_' + tag)
    cam.set_editor_property('tags', [tag])
    cam.set_folder_path('TriggerMenu')
    cam.camera_component.set_editor_property('field_of_view', fov)
    cam.camera_component.set_editor_property('constrain_aspect_ratio', False)
    return cam

# Cameras stay editable as regular actors in the menu map.
camera('MenuOverview', (5500, 1500, 3500), (11500, 6500, 300), 70)
camera('MenuBrowser', (8618, 4458, 420), (11500, 4458, 420), 70)
camera('MenuLobby', (9070, 4700, 410), (8618, 4350, 345), 58)
marker = actors.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(8618,4458,346), unreal.Rotator(pitch=0,yaw=-20,roll=0))
marker.set_actor_label('TriggerMenu_Preview')
marker.set_editor_property('tags', ['MenuPreview'])
marker.set_folder_path('TriggerMenu')
# A small foreground cabin frames the browser; it is only visible on that page.
wood = unreal.load_asset('/Game/Assets/Environment/PostApo/Materials/MI_Wood')
for name, pos, scale in [
    ('LeftWall', (8850,4100,420), (.2,4.8,5)),
    ('RightWall', (8850,4816,420), (.2,4.8,5)),
    ('Sill', (8850,4458,345), (.5,2.6,.15)),
    ('Header', (8850,4458,505), (.3,2.6,.2)),
    ('Frame', (8850,4458,425), (.15,.1,1.5)),
    ('Floor', (8650,4458,280), (5,8,.15)),
    ('Ceiling', (8650,4458,550), (5,8,.2)),
]:
    prop = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*pos))
    prop.set_actor_label('TriggerMenu_' + name)
    prop.set_editor_property('tags', ['MenuBrowserSet'])
    prop.set_folder_path('TriggerMenu/BrowserCabin')
    prop.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
    prop.static_mesh_component.set_material(0, wood)
    prop.set_actor_scale3d(unreal.Vector(*scale))
light = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(8880,4490,530))
light.set_actor_label('TriggerMenu_PreviewLight')
light.set_editor_property('tags', ['MenuLobbySet'])
light.set_folder_path('TriggerMenu')
light.point_light_component.set_editor_property('intensity', 45)
light.point_light_component.set_editor_property('attenuation_radius', 900)
light.point_light_component.set_editor_property('cast_shadows', False)
fill = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(8700,4458,450))
fill.set_actor_label('TriggerMenu_CabinLight')
fill.set_editor_property('tags', ['MenuBrowserSet'])
fill.set_folder_path('TriggerMenu/BrowserCabin')
fill.point_light_component.set_editor_property('intensity', 12)
fill.point_light_component.set_editor_property('attenuation_radius', 450)
fill.point_light_component.set_editor_property('cast_shadows', False)
for actor in actors.get_all_level_actors():
    if actor.get_actor_label() == 'LAN_Test_SpawnPlatform':
        actor.static_mesh_component.set_material(0, unreal.load_asset('/Game/Assets/Environment/PostApo/Materials/MI_Planks'))
assert unreal.EditorLoadingAndSavingUtils.save_map(world, target)
Path('D:/UnrealWorkspace/Study02/Saved/menu_setup.json').write_text(json.dumps({'map':target,'cameras':3,'saved':True}))
unreal.log('TRIGGER menu setup completed')
# [AI] 끝

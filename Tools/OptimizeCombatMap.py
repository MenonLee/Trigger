# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Optimize PostApo props without deleting source texture data or gameplay geometry.
Run with PIE stopped. Previous settings are recorded in Saved/MapOptimization/changes.json.
"""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
out=root/'Saved/MapOptimization';out.mkdir(parents=True,exist_ok=True)
assert not unreal.EditorLevelLibrary.get_pie_worlds(False),'Stop PIE first'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert level.load_level('/Game/Game/Maps/PostApo_Rifle_Test')
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
registry=unreal.AssetRegistryHelpers.get_asset_registry()
manifest=out/'changes.json'
changes=json.loads(manifest.read_text()) if manifest.exists() else {'textures':{},'components':{}}
def record(kind,key,value):
    changes[kind].setdefault(key,value)
    manifest.write_text(json.dumps(changes,indent=2))
keep=('T_Old_Wood','T_TerrainBackdrop','T_Rock','T_Grunge','T_Ground')
changed_textures=[]
for data in registry.get_assets_by_path('/Game/Assets/Environment/PostApo/Textures',recursive=True):
    if str(data.asset_class_path.asset_name)!='Texture2D' or str(data.asset_name).startswith(keep):continue
    t=data.get_asset()
    if max(t.blueprint_get_size_x(),t.blueprint_get_size_y())<=2048:continue
    record('textures',t.get_path_name(),{'max_texture_size':t.get_editor_property('max_texture_size')})
    t.set_editor_property('max_texture_size',2048)
    assert unreal.EditorAssetLibrary.save_loaded_asset(t)
    assert t.get_editor_property('max_texture_size')==2048
    changed_textures.append(t.get_path_name())
counts={'debris_culling':0,'cable_updates':0}
for a in actors.get_all_level_actors():
    if isinstance(a,unreal.StaticMeshActor):
        c=a.static_mesh_component
        mesh=c.static_mesh
        if not mesh:continue
        name=mesh.get_name()
        distance=25000 if name.startswith(('SM_Rubbish_01','SM_Rubbish_02','SM_Rubbish_03')) else 0
        if distance:
            record('components',c.get_path_name(),{'ld_max_draw_distance':c.get_editor_property('ld_max_draw_distance')})
            c.set_cull_distance(distance)
            counts['debris_culling']+=1
    for c in a.get_components_by_class(unreal.CableComponent):
        if c.get_editor_property('enable_collision'):continue
        keys=['skip_cable_update_when_not_visible','skip_cable_update_when_not_owner_recently_rendered']
        record('components',c.get_path_name(),{k:c.get_editor_property(k) for k in keys})
        for k in keys:c.set_editor_property(k,True)
        counts['cable_updates']+=1
assert level.save_current_level()
assert level.load_level('/Game/Game/Maps/PostApo_Rifle_Test')
# Verify instance settings survive map serialization and Blueprint reconstruction.
verified=0
for a in actors.get_all_level_actors():
    for c in a.get_components_by_class(unreal.PrimitiveComponent):
        if c.get_path_name() not in changes['components']:continue
        if isinstance(c,unreal.CableComponent):
            assert c.get_editor_property('skip_cable_update_when_not_owner_recently_rendered')
        else:assert c.get_editor_property('ld_max_draw_distance') ==25000
        verified+=1
assert verified==sum(counts.values()),(verified,counts)
assert len([a for a in actors.get_all_level_actors() if 'ArenaSpawn' in [str(t) for t in a.tags]])==12
(out/'result.json').write_text(json.dumps({'textures':len(changed_textures),'components':counts,'verified':verified},indent=2))
# [AI] 끝

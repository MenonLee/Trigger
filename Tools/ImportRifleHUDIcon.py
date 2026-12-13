# [AI: ChatGPT/Codex] 시작 - AI 지원 범위·개별 행 미분리
"""Import the generated weapon icon; run once in the editor, with PIE stopped."""
import unreal
from pathlib import Path
folder = '/Game/Game/UI'
assert not unreal.EditorAssetLibrary.does_asset_exist(folder + '/M_AK47_Icon'), 'Icon already imported; do not rebuild a material referenced by a loaded HUD'
assets = unreal.AssetToolsHelpers.get_asset_tools()
task = unreal.AssetImportTask()
task.set_editor_property('filename', str(Path(unreal.Paths.project_dir()) / 'Design/UI/AK47_Icon_Generated.png'))
task.set_editor_property('destination_path', folder)
task.set_editor_property('destination_name', 'T_AK47_Icon')
task.set_editor_property('automated', True)
task.set_editor_property('replace_existing', True)
assets.import_asset_tasks([task])
texture = unreal.load_asset(folder + '/T_AK47_Icon')
assert texture
texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
material = assets.create_asset('M_AK47_Icon', folder, unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('disable_depth_test', True)
sample = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionTextureSample)
sample.set_editor_property('texture', texture)
sample.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
invert = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionOneMinus)
assert unreal.MaterialEditingLibrary.connect_material_expressions(sample, '', invert, '')
tint = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
tint.set_editor_property('constant', unreal.LinearColor(.82, .79, .71, 1))
assert unreal.MaterialEditingLibrary.connect_material_property(tint, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
# Remove the generated image's faint off-white background while retaining antialiased edges.
offset = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionSubtract)
offset.set_editor_property('const_b', .15)
gain = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionMultiply)
gain.set_editor_property('const_b', 1.18)
clip = unreal.MaterialEditingLibrary.create_material_expression(material, unreal.MaterialExpressionSaturate)
assert unreal.MaterialEditingLibrary.connect_material_expressions(invert, '', offset, 'A')
assert unreal.MaterialEditingLibrary.connect_material_expressions(offset, '', gain, 'A')
assert unreal.MaterialEditingLibrary.connect_material_expressions(gain, '', clip, '')
assert unreal.MaterialEditingLibrary.connect_material_property(clip, '', unreal.MaterialProperty.MP_OPACITY)
unreal.MaterialEditingLibrary.recompile_material(material)
for asset in [texture, material]: unreal.EditorAssetLibrary.save_loaded_asset(asset)
# [AI] 끝

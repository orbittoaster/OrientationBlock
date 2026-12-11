"""Run with the Unreal editor Python commandlet after generating the texture maps."""

import os
from pathlib import Path
import unreal

ROOT = "/OrientationBlock"
maps = Path(os.environ["ORIENTATION_BLOCK_MAPS"])
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ROOT], force_rescan=True)


def load_texture(name, compression, srgb):
    task = unreal.AssetImportTask()
    task.filename = str(maps / (name + ".png"))
    task.destination_path = ROOT
    task.destination_name = name
    task.factory = unreal.TextureFactory()
    task.automated = True
    task.replace_existing = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(ROOT + "/" + name)
    assert texture, name
    texture.get_editor_property("asset_import_data").scripted_add_filename(name + ".png", 0, "")
    texture.set_editor_property("compression_settings", compression)
    texture.set_editor_property("srgb", srgb)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    return texture


def make_material():
    editor = unreal.MaterialEditingLibrary
    material_path = ROOT + "/M_Block"
    if unreal.EditorAssetLibrary.does_asset_exist(material_path):
        material = unreal.EditorAssetLibrary.load_asset(material_path)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_Block", ROOT, unreal.Material, unreal.MaterialFactoryNew())
    editor.delete_all_material_expressions(material)

    def sample(texture, sampler, y):
        node = editor.create_material_expression(material, unreal.MaterialExpressionTextureSample, -420, y)
        node.set_editor_property("texture", texture)
        node.set_editor_property("sampler_type", sampler)
        return node

    compression = unreal.TextureCompressionSettings
    sampler = unreal.MaterialSamplerType
    prop = unreal.MaterialProperty
    albedo = sample(load_texture("T_BlockColor", compression.TC_DEFAULT, True), sampler.SAMPLERTYPE_COLOR, -300)
    packed = sample(load_texture("T_BlockSurface", compression.TC_MASKS, False), sampler.SAMPLERTYPE_MASKS, 0)
    normal = sample(load_texture("T_BlockNormal", compression.TC_NORMALMAP, False), sampler.SAMPLERTYPE_NORMAL, 300)
    load_texture("T_BlockIcon", compression.TC_DEFAULT, True)

    for node, channel, destination in (
        (albedo, "RGB", prop.MP_BASE_COLOR),
        (packed, "G", prop.MP_ROUGHNESS),
        (packed, "B", prop.MP_METALLIC),
        (normal, "RGB", prop.MP_NORMAL),
    ):
        assert editor.connect_material_property(node, channel, destination)
    editor.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)


make_material()
assert unreal.OrientationBlockAssetBuilder.build_assets()
assert unreal.EditorAssetLibrary.save_directory(ROOT, only_if_is_dirty=False)
for slope in range(46):
    mesh = unreal.EditorAssetLibrary.load_asset(f"{ROOT}/SM_Block_{slope:02d}")
    assert mesh, slope
    bounds = mesh.get_bounds()
    assert all(abs(getattr(bounds.box_extent, axis) - 50.0) < 0.01 for axis in ("x", "y", "z")), slope
unreal.log("ORIENTATION_BLOCK_ASSETS_READY")

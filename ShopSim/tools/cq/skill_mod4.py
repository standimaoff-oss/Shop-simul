# Модуль из регламента TZ_SKILL_Blender_UV_Texturing_ArenaAI.md (раздел 4), без изменений
import os
import bpy

def build_shared_blender43_pbr_material(
    mesh_objects,
    mat_name: str,
    base_color_path: str,
    normal_path: str = None,
    roughness_path: str = None,
    height_path: str = None,
    metallic_val: float = 0.0,
):
    """
    Создаёт glTF-совместимый Principled BSDF материал под API Blender 4.3.
    Предварительно очищает кэш старых запакованных текстур, чтобы гарантировать чтение свежих карт с диска.
    """
    target_files = {
        os.path.basename(p)
        for p in [base_color_path, normal_path, roughness_path, height_path]
        if p
    }
    for img in list(bpy.data.images):
        if img.name in target_files or os.path.basename(img.filepath) in target_files:
            bpy.data.images.remove(img)

    old_mat = bpy.data.materials.get(mat_name)
    if old_mat:
        bpy.data.materials.remove(old_mat)

    mat = bpy.data.materials.new(name=mat_name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    nodes.clear()

    out_node = nodes.new("ShaderNodeOutputMaterial")
    bsdf = nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Metallic"].default_value = metallic_val
    bsdf.inputs["Specular IOR Level"].default_value = 0.5  # Имя сокета в Blender 4.3!
    links.new(bsdf.outputs["BSDF"], out_node.inputs["Surface"])

    uv_node = nodes.new("ShaderNodeUVMap")
    for obj in mesh_objects:
        if obj.type == "MESH" and obj.data.uv_layers.active:
            uv_node.uv_map = obj.data.uv_layers.active.name
            break

    # Base Color — СТРОГО sRGB
    tex_col = nodes.new("ShaderNodeTexImage")
    tex_col.image = bpy.data.images.load(base_color_path, check_existing=False)
    tex_col.image.colorspace_settings.name = "sRGB"
    links.new(uv_node.outputs["UV"], tex_col.inputs["Vector"])
    links.new(tex_col.outputs["Color"], bsdf.inputs["Base Color"])

    # Roughness — СТРОГО Non-Color
    if roughness_path and os.path.exists(roughness_path):
        tex_r = nodes.new("ShaderNodeTexImage")
        tex_r.image = bpy.data.images.load(roughness_path, check_existing=False)
        tex_r.image.colorspace_settings.name = "Non-Color"
        links.new(uv_node.outputs["UV"], tex_r.inputs["Vector"])
        links.new(tex_r.outputs["Color"], bsdf.inputs["Roughness"])

    # Normal Map — СТРОГО Non-Color -> ShaderNodeNormalMap (TANGENT)
    if normal_path and os.path.exists(normal_path):
        tex_n = nodes.new("ShaderNodeTexImage")
        tex_n.image = bpy.data.images.load(normal_path, check_existing=False)
        tex_n.image.colorspace_settings.name = "Non-Color"
        norm_node = nodes.new("ShaderNodeNormalMap")
        norm_node.inputs["Strength"].default_value = 1.0
        links.new(uv_node.outputs["UV"], tex_n.inputs["Vector"])
        links.new(tex_n.outputs["Color"], norm_node.inputs["Color"])
        links.new(norm_node.outputs["Normal"], bsdf.inputs["Normal"])

    # Дополнительный мягкий рендерный бамп/смещение для Cycles (опционально)
    if height_path and os.path.exists(height_path):
        tex_h = nodes.new("ShaderNodeTexImage")
        tex_h.image = bpy.data.images.load(height_path, check_existing=False)
        tex_h.image.colorspace_settings.name = "Non-Color"
        disp_node = nodes.new("ShaderNodeDisplacement")
        disp_node.inputs["Midlevel"].default_value = 0.5
        disp_node.inputs["Scale"].default_value = 0.015
        links.new(uv_node.outputs["UV"], tex_h.inputs["Vector"])
        links.new(tex_h.outputs["Color"], disp_node.inputs["Height"])
        links.new(disp_node.outputs["Displacement"], out_node.inputs["Displacement"])

    for obj in mesh_objects:
        if obj.type == "MESH":
            obj.data.materials.clear()
            obj.data.materials.append(mat)
    return mat


def configure_safe_cycles_and_export(glb_path: str, blend_path: str, samples: int = 32, res_x: int = 768, res_y: int = 576):
    """Настраивает безопасный CPU Cycles (без денойзера) и экспортирует .glb + упакованный .blend без .blend1."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False  # ОБЯЗАТЕЛЬНО в Debian Blender 4.3!
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.image_settings.file_format = "PNG"

    # Отключаем генерацию тяжёлых резервных копий .blend1 (экономия 35-45 МБ в снапшоте!)
    bpy.context.preferences.filepaths.save_version = 0

    if glb_path:
        bpy.ops.export_scene.gltf(
            filepath=glb_path,
            export_format="GLB",
            use_selection=False,
            export_apply=True,
            export_texcoords=True,
            export_normals=True,
            export_materials="EXPORT",
            export_image_format="JPEG",
            export_jpeg_quality=92,
            export_draco_mesh_compression_enable=False,
        )

    if blend_path:
        bpy.ops.file.pack_all()
        bpy.ops.wm.save_as_mainfile(filepath=blend_path, compress=True)

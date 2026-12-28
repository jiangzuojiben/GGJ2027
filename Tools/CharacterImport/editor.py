"""UE 5.9 editor side. Invoke through __main__.py."""
import asyncio
import json
import math
from pathlib import Path
import traceback
import uuid

import unreal as ue

TARGET = "/Game/ActionRPG/Assets/GoW"
library = ue.EditorAssetLibrary


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def dirty():
    api = ue.EditorLoadingAndSavingUtils
    return [p.get_name() for p in (*api.get_dirty_map_packages(), *api.get_dirty_content_packages())]


def fixture():
    content = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.engine_content_dir()))
    fbx = content / "FbxEditorAutomation"
    hero = dict(file=str(fbx / "AnimatedCharacter.fbx"), kind="skeletal", scale=1.0,
                rotation=[0, 0, 0], color=str(content / "Slate/Checkerboard.png"))
    prop = dict(hero, file=str(fbx / "Cube_Blue.fbx"), kind="static",
                socket=dict(bone="HandRight", offset=[1, 2, 3], rotation=[10, 20, 30]))
    shield = dict(prop, socket=dict(bone="HandLeft", offset=[-1, 0, 1], rotation=[0, 90, 0]))
    clip = dict(name="Example", file=hero["file"], group="Test", root_motion=True,
                delta_cm=[0, 0, -14], tolerance_cm=0.01)
    return dict(meshes=dict(Hero=hero, Enemy=hero, Axe=prop, Shield=shield), clips=[clip])


def import_one(folder, name, source, expected, options=None):
    task = ue.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = source, folder, name
    task.automated, task.replace_existing, task.save = True, False, False
    if options:
        task.factory, task.options = ue.FbxFactory(), options
    else:
        task.factory = ue.TextureFactory()
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    found = [a for a in task.get_objects() if isinstance(a, expected)]
    require(len(found) == 1, f"{source} expected one {expected.__name__}: {task.imported_object_paths}")
    asset = found[0]
    require(asset.get_path_name().startswith(folder + "/"), f"Outside destination: {asset}")
    return asset


def fbx_options(mesh, skeleton=None):
    opt = ue.FbxImportUI()
    anim = skeleton is not None
    skeletal = mesh["kind"] == "skeletal"
    types = ue.FBXImportType
    kind = types.FBXIT_ANIMATION if anim else types.FBXIT_SKELETAL_MESH if skeletal else types.FBXIT_STATIC_MESH
    opt.automated_import_should_detect_type = False
    opt.original_import_type = opt.mesh_type_to_import = kind
    opt.import_as_skeletal, opt.import_mesh, opt.import_animations = skeletal, not anim, anim
    opt.import_textures = opt.import_materials = opt.create_physics_asset = False
    opt.skeleton = skeleton
    opt.static_mesh_import_data.combine_meshes = True
    for settings in (opt.skeletal_mesh_import_data, opt.static_mesh_import_data, opt.anim_sequence_import_data):
        settings.convert_scene = settings.convert_scene_unit = True
        settings.force_front_x_axis = False
        settings.import_uniform_scale = mesh["scale"]
        settings.import_rotation = ue.Rotator(*mesh["rotation"])
    return opt


def bind_color(folder, role, mesh, source):
    texture = import_one(folder, "T_" + role, source, ue.Texture2D)
    mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_" + role, folder, ue.Material, ue.MaterialFactoryNew())
    require(mat, "Material creation failed")
    api = ue.MaterialEditingLibrary
    sample = api.create_material_expression(mat, ue.MaterialExpressionTextureSample, -340, 0)
    sample.set_editor_property("texture", texture)
    require(api.connect_material_property(sample, "RGB", ue.MaterialProperty.MP_BASE_COLOR), role)
    errors = api.recompile_material(mat)
    require(not errors, f"{role} material errors: {errors}")
    require(texture in api.get_material_used_textures(mat), f"{role} missing base color")
    skeletal = isinstance(mesh, ue.SkeletalMesh)
    slots = mesh.get_editor_property("materials" if skeletal else "static_materials")
    require(len(slots), f"No material slots: {role}")
    for index, slot in enumerate(slots):
        slot.set_editor_property("material_interface", mat)
        slots[index] = slot
    mesh.set_editor_property("materials" if skeletal else "static_materials", slots)
    actual = [s.get_editor_property("material_interface") for s in
              mesh.get_editor_property("materials" if skeletal else "static_materials")]
    require(all(m == mat for m in actual), f"{role}: {actual}, expected {mat}")


def trajectory(seq, root, clip):
    keys = ue.AnimationLibrary.get_num_keys(seq)
    require(keys >= 2 and seq.get_play_length() > 0, "Empty animation")
    opts = ue.AnimPoseEvaluationOptions()
    poses = ue.AnimPoseExtensions
    samples = []
    for frame in range(keys):
        pose = poses.get_anim_pose_at_frame(seq, frame, opts)
        if frame == 0:
            require(root in map(str, poses.get_bone_names(pose)), f"Missing root: {root}")
        transform = poses.get_bone_pose(pose, root, ue.AnimPoseSpaces.LOCAL)
        p = transform.translation
        sample = [p.x, p.y, p.z, transform.rotation.rotator().yaw]
        require(all(map(math.isfinite, sample)), f"Invalid root at frame {frame}")
        samples.append(sample)
    delta = [b - a for a, b in zip(samples[0][:3], samples[-1][:3])]
    if "delta_cm" in clip:
        require(math.dist(delta, clip["delta_cm"]) <= clip["tolerance_cm"],
                f"{clip['name']} root delta out of tolerance: {delta}")
    seq.set_editor_property("enable_root_motion", clip["root_motion"])
    require(seq.get_editor_property("enable_root_motion") == clip["root_motion"], "Root motion flag")
    return dict(path=seq.get_path_name(), seconds=seq.get_play_length(), delta_cm=delta,
                root_xyz_cm_yaw_deg=samples, root_motion=clip["root_motion"])


async def build(folder, batch, report):
    meshes = {}
    editor = ue.get_editor_subsystem(ue.SkeletalMeshEditorSubsystem)
    for role, item in batch["meshes"].items():
        skeletal = item["kind"] == "skeletal"
        name = ("SK_" if skeletal else "SM_") + role
        mesh = import_one(folder + "/" + role, name, item["file"],
                          ue.SkeletalMesh if skeletal else ue.StaticMesh, fbx_options(item))
        meshes[role] = mesh
        bind_color(folder + "/" + role, role, mesh, item["color"])
        await asyncio.sleep(0)
    hero = meshes["Hero"]
    skeleton = hero.get_editor_property("skeleton")
    bones = editor.list_bones(hero)
    roots = [b.name for b in bones if not b.parent_name]
    require(skeleton and len(roots) == 1, f"Invalid hero hierarchy: {roots}")
    report.update(root=roots[0], bones=len(bones), sockets={}, animations={})
    for role in ("Axe", "Shield"):
        spec = batch["meshes"][role]["socket"]
        bone = spec["bone"]
        require(bone in {b.name for b in bones}, f"Missing attachment bone: {bone}")
        rotation = ue.Rotator(*spec["rotation"])
        transform = ue.Transform(location=spec["offset"], rotation=rotation)
        editor.add_socket(hero, role + "Socket", bone, transform)
        socket = next(s for s in editor.list_sockets(hero) if s.name == role + "Socket")
        require(socket.bone_name == bone, f"Socket bone mismatch: {role}")
        loc, rot = socket.relative_location, socket.relative_rotation
        offset = [loc.x, loc.y, loc.z]
        require(math.dist(offset, spec["offset"]) < 0.001 and
                rot.quaternion().angular_distance(rotation.quaternion()) < 0.001, f"Socket offset: {role}")
        report["sockets"][socket.name] = dict(bone=bone, offset=offset, rotation=[rot.roll, rot.pitch, rot.yaw])
    for clip in batch["clips"]:
        seq = import_one(folder + "/Animations/" + clip["group"] + "/" + clip["name"],
                         "A_" + clip["name"], clip["file"], ue.AnimSequence,
                         fbx_options(batch["meshes"]["Hero"], skeleton))
        require(seq.get_editor_property("skeleton") == skeleton, "Animation skeleton mismatch")
        report["animations"][clip["name"]] = trajectory(seq, roots[0], clip)
        await asyncio.sleep(0)


def audit(paths, report):
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    options = ue.AssetRegistryDependencyOptions(include_game_package_references=True,
                                                include_editor_only_package_references=True,
                                                include_hard_package_references=True,
                                                include_soft_package_references=True)
    missing = set()
    report["game_dependencies"] = {}
    for path in paths:
        require(library.load_asset(path), f"Cannot load {path}")
        package = path.split(".")[0]
        deps = registry.get_dependencies(package, options)
        require(deps is not None, f"No registry data for {package}")
        local = sorted(str(d) for d in deps if str(d).startswith("/Game/"))
        report["game_dependencies"][package] = local
        missing.update(d for d in local if not library.does_asset_exist(d))
    report["missing_game_packages"] = sorted(missing)
    require(not missing, f"Missing packages: {missing}")


async def run(mode, batch, output):
    smoke = mode == "smoke"
    folder = "/Game/E01T3Smoke_" + uuid.uuid4().hex if smoke else TARGET
    report = dict(mode=mode, folder=folder, success=False, dirty_before=dirty(), assets=[])
    cleanup = False
    try:
        require(not report["dirty_before"], "Unsaved work present")
        if mode != "inspect":
            require(not library.does_directory_exist(folder), f"Destination exists: {folder}")
            cleanup = smoke
            batch = fixture() if smoke else batch
            report["inputs"] = batch
            await build(folder, batch, report)
        paths = list(library.list_assets(folder, recursive=True, include_folder=False))
        report["assets"] = paths
        require(paths, f"No assets under {folder}")
        if mode != "inspect":
            for path in paths:
                require(path.startswith(folder + "/") and library.save_asset(path), f"Cannot save {path}")
            await asyncio.sleep(0)
        audit(paths, report)
        if smoke:
            require(any(report["game_dependencies"].values()), "No test package dependencies found")
        report["success"] = True
    except Exception:
        report["error"] = traceback.format_exc()
    finally:
        if cleanup and library.does_directory_exist(folder):
            # Delete materials before their textures to avoid recompiling a dangling sample.
            for asset in library.list_assets(folder, recursive=True, include_folder=False):
                if asset.startswith(folder + "/") and asset.rsplit("/", 1)[1].startswith("M_"):
                    library.delete_asset(asset)
            if not library.delete_directory(folder):
                report.update(success=False, error=f"Smoke cleanup failed: {folder}")
        report["dirty_after"] = dirty()
        if report["dirty_after"]:
            report.update(success=False, error=report.get("error", "Unsaved packages remain"))
        Path(output).write_text(json.dumps(report, indent=2, allow_nan=False), "utf-8")
    return "done"

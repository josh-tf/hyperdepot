"""Run inside the CSS Unreal Editor: creates Hyperdepot's Blueprint classes, models, research tree and keys.

Each building is a child of its vanilla one (so it keeps the hologram, UI and behaviour) with a model of ours in place of the
game's (docs/models.md), plus a build menu descriptor and a recipe. Names, costs and
unlocks are set at runtime (Hyperdepot.cpp), which also gives the buildings their behaviour by class.
"""
import json
from pathlib import Path

import unreal


def table_text(key):
    """Translatable text from the string table Hyperdepot.cpp registers; a plain Python string would stay English."""
    text = unreal.TextLibrary.text_from_string_table("Hyperdepot", key)
    if not text.is_from_string_table() or "MISSING" in str(text):
        raise RuntimeError("No string table entry " + key)
    return text


tools = unreal.AssetToolsHelpers.get_asset_tools()
base = "/Game/FactoryGame/Buildable/Factory/"


def blueprint(name, parent_class):
    if parent_class is None:
        raise RuntimeError("Missing parent class for " + name)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    asset = tools.create_asset(name, "/Hyperdepot", unreal.Blueprint, factory)
    if asset is None:
        raise RuntimeError("Could not create " + name)
    unreal.BlueprintEditorLibrary.compile_blueprint(asset)
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        raise RuntimeError("Could not save " + name)
    return asset


PARTS = [("HyperdepotPort", "CA_SplitterProgrammable/Build_ConveyorAttachmentSplitterProgrammable"),
         ("HyperdepotUploader", "CentralStorage/Build_CentralStorage")]
for name, parent in PARTS:
    blueprint("Build_" + name, unreal.EditorAssetLibrary.load_blueprint_class(base + parent))
    blueprint("Desc_" + name, unreal.load_class(None, "/Script/Hyperdepot.HyperdepotDescriptor"))
    blueprint("Recipe_" + name, unreal.load_class(None, "/Script/Hyperdepot.HyperdepotRecipe"))
# The MAM researches: where each sits in the tree, and which one it leads on from. Researches in Hyperdepot.cpp has the same names.
RESEARCHES = {"Research_Hyperdepot": ((3, 0), None),
              "Research_HyperdepotPort": ((3, 1), "Research_Hyperdepot"),
              "Research_HyperdepotSize1": ((2, 2), "Research_HyperdepotPort"),
              "Research_HyperdepotSpeed1": ((4, 2), "Research_HyperdepotPort"),
              "Research_HyperdepotSize2": ((2, 3), "Research_HyperdepotSize1"),
              "Research_HyperdepotSpeed2": ((4, 3), "Research_HyperdepotSpeed1")}
for name in RESEARCHES:
    blueprint(name, unreal.load_class(None, "/Script/Hyperdepot.HyperdepotSchematic"))

# The splitter swaps itself for the vanilla lift splitter when aimed at a conveyor lift; the port must stay a port.
port = unreal.EditorAssetLibrary.load_asset("/Hyperdepot/Build_HyperdepotPort")
unreal.get_default_object(port.generated_class()).set_editor_property("mHologramOverrides", [])
# The splitter starts with an Any rule, which means nothing on a port.
unreal.get_default_object(port.generated_class()).set_editor_property("mSortRules", [])
unreal.BlueprintEditorLibrary.compile_blueprint(port)
if not unreal.EditorAssetLibrary.save_loaded_asset(port):
    raise RuntimeError("Could not save Build_HyperdepotPort")
if unreal.get_default_object(port.generated_class()).get_editor_property("mHologramOverrides"):
    raise RuntimeError("Build_HyperdepotPort kept its hologram overrides")
if unreal.get_default_object(port.generated_class()).get_editor_property("mSortRules"):
    raise RuntimeError("Build_HyperdepotPort kept the splitter's Any rule")

# Models. Ours take the place of the game's own meshes, at the same transform.
assets = Path(__file__).resolve().parents[1] / "assets"
L = unreal.MaterialEditingLibrary
PORTAL_GLOW = unreal.LinearColor(0.36, 0.03, 1.0, 1.0)  # at or below 1, brighter washes out


def save(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_name())
    return asset


def vanilla(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing game asset: " + path)
    return asset


def import_file(path, folder, options=None):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path = str(assets / path), "/Hyperdepot/" + folder
    task.automated = task.replace_existing = True
    if options:
        task.options, task.factory = options, unreal.FbxFactory()
    tools.import_asset_tasks([task])
    asset = unreal.EditorAssetLibrary.load_asset("/Hyperdepot/%s/%s" % (folder, Path(path).stem))
    if asset is None:
        raise RuntimeError("Import failed: " + path)
    return asset


def recoloured(name, parent, textures=None):
    """The game's material with violet lights. Every inherited parameter is set on the instance itself: the build gun's
    materialise effect copies only an instance's own (as Hyperbelt's make-assets.py)."""
    material = tools.create_asset(name, "/Hyperdepot/Models", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = vanilla(base + parent)
    L.set_material_instance_parent(material, parent)
    for kind in ("texture", "scalar", "vector"):
        get = getattr(L, "get_material_instance_%s_parameter_value" % kind)
        put = getattr(L, "set_material_instance_%s_parameter_value" % kind)
        for parameter in getattr(L, "get_%s_parameter_names" % kind)(parent):
            put(material, parameter, get(material, parameter))
    for parameter, texture in (textures or {}).items():
        L.set_material_instance_texture_parameter_value(material, parameter, texture)
    L.set_material_instance_vector_parameter_value(material, "Emissive Color", PORTAL_GLOW)
    L.update_material_instance(material)
    return save(material)


light_textures = {}
for parameter, kind, compression in (("Albedo", "BC", None), ("ReflectionMap", "Refl", unreal.TextureCompressionSettings.TC_MASKS),
                                     ("AOMasks", "AOMasks", unreal.TextureCompressionSettings.TC_MASKS),
                                     ("Normal", "N", unreal.TextureCompressionSettings.TC_NORMALMAP)):
    texture = import_file("T_HyperdepotLight_%s.png" % kind, "Models")
    if compression:
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", compression)
    light_textures[parameter] = save(texture)
def screen():
    """The display on the uploader's side: its picture, glowing a little (as Teleport Logistics' screens)."""
    picture = save(import_file("T_HyperdepotScreen.png", "Models"))
    material = tools.create_asset("M_HyperdepotScreen", "/Hyperdepot/Models", unreal.Material, unreal.MaterialFactoryNew())
    node = L.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 0)
    node.set_editor_property("texture", picture)
    L.connect_material_property(node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    if not L.connect_material_property(node, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("The screen's material did not take its picture")
    rough = L.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 300)
    rough.set_editor_property("r", .33)
    L.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    L.recompile_material(material)
    return save(material)


slots = {"factory": vanilla("/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01"),
         "decal": vanilla("/Game/FactoryGame/Buildable/-Shared/Material/DecalColor_Masked"),
         "panel": vanilla("/Game/FactoryGame/Buildable/-Shared/Material/Decal_Normal"),
         "light": recoloured("MI_HyperdepotLight", "CentralStorage/Material/MI_CentralStorage_01", light_textures),
         "screen": screen()}
built = json.loads((assets / "collision.json").read_text())

options = unreal.FbxImportUI()
options.import_mesh = True
options.import_as_skeletal = options.import_materials = options.import_textures = False
options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
options.static_mesh_import_data.combine_meshes = True
options.static_mesh_import_data.auto_generate_collision = False
options.static_mesh_import_data.generate_lightmap_u_vs = False
options.static_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
reduction = unreal.StaticMeshReductionOptions()
reduction.set_editor_property("auto_compute_lod_screen_size", False)
levels = []
for triangles, screen in ((1.0, 1.0), (0.5, 0.2), (0.2, 0.07)):
    level = unreal.StaticMeshReductionSettings()
    level.set_editor_property("percent_triangles", triangles)
    level.set_editor_property("screen_size", screen)
    levels.append(level)
reduction.set_editor_property("reduction_settings", levels)


def model(name):
    """collision.json has the bounds and the collision boxes, in the axes of the game's mesh it replaces."""
    mesh = import_file("SM_Hyperdepot%s.obj" % name, "Models", options)
    for index, slot in enumerate(mesh.static_materials):
        mesh.set_material(index, slots[str(slot.material_slot_name)])
    box = mesh.get_bounding_box()
    for got, want in zip((box.min, box.max), built[name]["bounds"]):
        if max(abs(a - b) for a, b in zip((got.x, got.y, got.z), want)) > 2:
            raise RuntimeError("%s was imported with the wrong size or axes: %s" % (name, box))
    if editor.set_lods(mesh, reduction) != len(levels):
        raise RuntimeError("Could not make LODs for " + name)
    editor.remove_collisions(mesh)
    geometry, elements = unreal.KAggregateGeom(), []
    for about in built[name]["boxes"]:
        element = unreal.KBoxElem()
        element.set_editor_property("center", unreal.Vector(*about["center"]))
        for axis, length in zip(("x", "y", "z"), about["size"]):
            element.set_editor_property(axis, length)
        element.set_editor_property("rotation", unreal.Rotator(roll=0, pitch=-about["turn"], yaw=about["yaw"]))
        elements.append(element)
    geometry.set_editor_property("box_elems", elements)
    mesh.get_editor_property("body_setup").set_editor_property("agg_geom", geometry)
    if editor.get_simple_collision_count(mesh) != len(elements):
        raise RuntimeError("%s did not keep its collision boxes" % name)
    return save(mesh)


port_mesh, uploader_mesh = model("Port"), model("Uploader")

# The port draws from a list of instances: the game's splitter, whose one mesh becomes ours.
stock = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(base + PARTS[0][1])).get_editor_property("mInstanceDataCDO")


def instance(*changes):
    """The splitter's own instance with some fields replaced; as text, since Python may not set them one by one."""
    data, = stock.get_editor_property("Instances")
    text = data.export_text()
    for old, new in changes:
        if text.count(old) != 1:
            raise RuntimeError("The splitter's instance data changed: no single %s in %s" % (old, text))
        text = text.replace(old, new)
    data.import_text(text)
    return data


stock_mesh = stock.get_editor_property("Instances")[0].get_editor_property("StaticMesh")
ours = instance((stock_mesh.get_path_name(), port_mesh.get_path_name()))
# The game's black fade in each mouth (188 by 172 cm, its middle 66 over the belt). The plane is 198 by 199 cm and faces +Y.
fog_mesh, fog = (vanilla("/Game/FactoryGame/Buildable/-Shared/Material/" + name) for name in ("InputFogPlane", "InputFog"))
fades = []
# Room for the paint data the game writes into every instance of a building: with less, placing the port crashes the game.
floats = ours.get_editor_property("NumCustomDataFloats")
if floats < 1:
    raise RuntimeError("The vanilla splitter's instance has no custom data")
for x, y, yaw in ((132, 0, -90), (0, 132, 0), (-132, 0, 90), (0, -132, 180)):
    turn = unreal.Rotator(roll=0, pitch=0, yaw=yaw).quaternion()
    fade = unreal.InstanceData()
    fade.import_text('(StaticMesh="%s",RelativeTransform=(Rotation=(X=0,Y=0,Z=%f,W=%f),Translation=(X=%d,Y=%d,Z=66),Scale3D=(X=0.934,Y=1,Z=0.848)),'
                     'OverridenMaterials=("%s"),bUseBatchedCollision=False,CollisionProfileName="NoCollision",bCastShadows=False,bCastDistanceFieldShadows=False,NumCustomDataFloats=%d)'
                     % (fog_mesh.get_path_name(), turn.z, turn.w, x, y, fog.get_path_name(), floats))
    fades.append(fade)
# Inside the class defaults: Python may only fill one in there.
instances = unreal.new_object(unreal.AbstractInstanceDataObject, outer=unreal.get_default_object(port.generated_class()),
                              name="HyperdepotPortInstances")
instances.set_editor_property("Instances", [ours, *fades])
unreal.get_default_object(port.generated_class()).set_editor_property("mInstanceDataCDO", instances)
unreal.BlueprintEditorLibrary.compile_blueprint(port)
save(port)
kept = unreal.get_default_object(port.generated_class()).get_editor_property("mInstanceDataCDO").get_editor_property("Instances")
if [i.get_editor_property("StaticMesh") for i in kept] != [port_mesh, *[fog_mesh] * 4] or any(i.get_editor_property("NumCustomDataFloats") != floats for i in kept) or any(fog.get_path_name() not in i.export_text() or "NoCollision" not in i.export_text() for i in kept[1:]):
    raise RuntimeError("Build_HyperdepotPort did not keep its models")
if len(stock.get_editor_property("Instances")) != 1 or stock.get_editor_property("Instances")[0].get_editor_property("StaticMesh") != stock_mesh:
    raise RuntimeError("The vanilla splitter was changed")

# The uploader is made of components: ours is its body, its haze becomes the black fade in the belt opening,
# and the Mercer Sphere goes, as its core is part of the model.
uploader = unreal.EditorAssetLibrary.load_asset("/Hyperdepot/Build_HyperdepotUploader")
subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
S = unreal.SubobjectDataBlueprintFunctionLibrary


def component(blueprint, name):
    for handle in subobjects.k2_gather_subobject_data_for_blueprint(blueprint):
        data = subobjects.k2_find_subobject_data_from_handle(handle)
        if str(S.get_variable_name(data)) == name:
            return handle, S.get_object_for_blueprint(data, blueprint)
    raise RuntimeError("%s has no %s" % (blueprint.get_name(), name))


HIDDEN = ("SM_GlowFogPlane_01", "MercerSphere")
stock_uploader = vanilla(base + PARTS[1][1])
before = {name: component(stock_uploader, name)[1].static_mesh for name in ("MainMesh", *HIDDEN)}
SHOWN = {"MainMesh": uploader_mesh, "SM_GlowFogPlane_01": fog_mesh, "MercerSphere": None}
for name, mesh in SHOWN.items():
    part = component(uploader, name)[1]
    if not part.get_path_name().startswith("/Hyperdepot/"):
        raise RuntimeError("The uploader's %s is still the game's own: %s" % (name, part.get_path_name()))
    part.set_editor_property("static_mesh", mesh)
component(uploader, "MainMesh")[1].set_editor_property("override_materials", [])
fade = component(uploader, "SM_GlowFogPlane_01")[1]
fade.set_editor_property("override_materials", [fog])
fade.set_editor_property("relative_location", unreal.Vector(0, -420, 182))
fade.set_editor_property("relative_rotation", unreal.Rotator(roll=0, pitch=0, yaw=180))
fade.set_editor_property("relative_scale3d", unreal.Vector(0.99, 1, 0.965))
fade.set_editor_property("cast_shadow", False)
fade.set_collision_profile_name("NoCollision")
unreal.BlueprintEditorLibrary.compile_blueprint(uploader)
save(uploader)
fade = component(uploader, "SM_GlowFogPlane_01")[1]
if any(component(uploader, name)[1].static_mesh != mesh for name, mesh in SHOWN.items()) or fade.get_collision_profile_name() != "NoCollision" or fade.get_material(0) != fog:
    raise RuntimeError("Build_HyperdepotUploader did not keep its model")
if any(component(stock_uploader, name)[1].static_mesh != mesh for name, mesh in before.items()):
    raise RuntimeError("The vanilla uploader was changed")

# Build menu icons.
def ui_icon(name):
    icon = import_file("icons/T_%s.png" % name, "Icons")
    icon.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    icon.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    # Mips, as the game's own icons have: the build menu draws them at about 85 px, and without mips they look jagged.
    icon.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    icon.set_editor_property("never_stream", True)
    return save(icon)


ui_icon("HyperCategory_128")  # the shared Hyper build menu tab: Hyperspawner's file, keep the mods' copies alike
for name, _ in PARTS:
    descriptor = unreal.EditorAssetLibrary.load_asset("/Hyperdepot/Desc_" + name)
    for size, field in ((256, "mSmallIcon"), (512, "mPersistentBigIcon")):
        icon = ui_icon("%s_%d" % (name, size))
        unreal.get_default_object(descriptor.generated_class()).set_editor_property(field, icon)
    unreal.BlueprintEditorLibrary.compile_blueprint(descriptor)
    save(descriptor)
    if unreal.get_default_object(descriptor.generated_class()).get_editor_property("mSmallIcon") is None:
        raise RuntimeError("Desc_%s did not keep its icon" % name)

# The MAM research tree. The node data is a Blueprint struct, so it is filled in from text with the game's own field names
# (as Hyperpipes' make-assets.py).
X, Y = "X_2_3FF107F84D30EB52DD50898C7D2CAD67", "Y_4_F18C5B824136D7759146338CAA496F0A"


def coordinate(at):
    return "(%s=%d,%s=%d)" % (X, at[0], Y, at[1])


def road(start, end):
    """Straight lines: across to the child's column, then down to it."""
    corner = [(end[0], start[1])] if end[0] != start[0] else []
    return "(%s, (Points_10_9533B9104470D8E053E7ACA5C4C9F865=(%s)))" % (coordinate(end), ",".join(map(coordinate, corner + [end])))


tree = blueprint("ResearchTree_Hyperdepot", unreal.FGResearchTree)
tree_class = tree.generated_class()
tree_defaults = unreal.get_default_object(tree_class)
node_class = unreal.EditorAssetLibrary.load_blueprint_class("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode")
nodes = []
for name, (at, parent) in RESEARCHES.items():
    roads = [road(at, child) for child, leads_from in RESEARCHES.values() if leads_from == name]
    data = ["Schematic_27_3663A42446FDB4387D0C81AFC23E225B=\"/Script/Engine.BlueprintGeneratedClass'/Hyperdepot/%s.%s_C'\"" % (name, name),
            "Coordinates_23_5A3DE6C040C7026EDEA49E9CE8612292=" + coordinate(at)]
    if parent:
        data.append("Parents_20_7A099B96409362536B743BA1CC77C234=(%s)" % coordinate(RESEARCHES[parent][0]))
    if roads:
        data.append("ChildrenAndRoads_34_758C9E0D4F09DAF4BBAD309358952A0A=(%s)" % ",".join(roads))
    node = unreal.new_object(node_class, outer=tree_defaults, name="HyperdepotNode" + name)
    struct = node.get_editor_property("mNodeDataStruct")
    struct.import_text("(" + ",".join(data) + ")")
    node.set_editor_property("mNodeDataStruct", struct)
    kept = node.get_editor_property("mNodeDataStruct").export_text()
    if name + "_C" not in kept or kept.count("Points_10_") != len(roads) or ("Parents_20_7A099B96409362536B743BA1CC77C234=((" in kept) != bool(parent):
        raise RuntimeError("%s's node did not take its data: %s" % (name, kept))
    nodes.append(node)
unreal.FGResearchTree.set_nodes(tree_class, nodes)
for name, key in (("mDisplayName", "ResearchTree"), ("mPreUnlockDisplayName", "ResearchTree"),
                  ("mPreUnlockDescription", "ResearchTreeBefore"), ("mPostUnlockDescription", "ResearchTreeAfter")):
    tree_defaults.set_editor_property(name, table_text(key))
unreal.BlueprintEditorLibrary.compile_blueprint(tree)
if not unreal.EditorAssetLibrary.save_loaded_asset(tree):
    raise RuntimeError("Could not save the research tree")
if len(unreal.FGResearchTree.get_nodes(tree.generated_class())) != len(RESEARCHES):
    raise RuntimeError("The research tree lost its nodes")

# The upload and restock keys: an action each, and a child of the game's player keys that maps them. Child contexts are switched
# on and off with their parent and listed in the game's own key settings, which is what makes them rebindable.
def data_asset(name, cls):
    asset = tools.create_asset(name, "/Hyperdepot/Inputs", cls, None)
    if asset is None:
        raise RuntimeError("Could not create " + name)
    return asset


keys = data_asset("MC_Hyperdepot", unreal.FGChildInputMappingContext)
keys.set_editor_property("mDisplayName", table_text("ResearchTree"))
keys.set_editor_property("mParentContext", unreal.load_asset("/Game/FactoryGame/Inputs/Player/MC_PlayerActions"))
KEYS = (("Upload", "U"), ("Restock", "Y"))
for name, letter in KEYS:
    action = data_asset("IA_Hyperdepot" + name, unreal.InputAction)
    key_settings = unreal.new_object(unreal.load_class(None, "/Script/EnhancedInput.PlayerMappableKeySettings"), outer=action)
    key_settings.set_editor_property("Name", "Hyperdepot_" + name)
    key_settings.set_editor_property("DisplayName", table_text("Key" + name))
    action.set_editor_property("PlayerMappableKeySettings", key_settings)
    key = unreal.Key()
    key.import_text(letter)
    keys.map_key(action, key)
    if not unreal.EditorAssetLibrary.save_loaded_asset(action, False):
        raise RuntimeError("Could not save " + action.get_name())
    if "Hyperdepot_" + name != str(action.get_editor_property("PlayerMappableKeySettings").get_editor_property("Name")):
        raise RuntimeError("The %s key lost its name" % name)
if not unreal.EditorAssetLibrary.save_loaded_asset(keys, False):
    raise RuntimeError("Could not save MC_Hyperdepot")
mapped = [str(m.get_editor_property("key").export_text()) for m in keys.get_editor_property("mappings")]
if not keys.get_editor_property("mParentContext") or mapped != [letter for _, letter in KEYS]:
    raise RuntimeError("The keys lost their parent or mapping: %s" % mapped)
unreal.log("Hyperdepot: classes, research tree and keys created")

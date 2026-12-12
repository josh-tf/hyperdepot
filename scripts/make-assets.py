"""Run inside the CSS Unreal Editor: creates Hyperdepot's Blueprint classes, research tree and upload key.

Each building is an empty child of its vanilla one (so it keeps the hologram, model, UI and behaviour), plus a build menu
descriptor and a recipe. Names, costs and the unlock are set at runtime (Hyperdepot.cpp), which also gives the
buildings their behaviour by class.
"""
import unreal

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
blueprint("Research_Hyperdepot", unreal.load_class(None, "/Script/Hyperdepot.HyperdepotSchematic"))

# The splitter swaps itself for the vanilla lift splitter when aimed at a conveyor lift; the port must stay a port.
port = unreal.EditorAssetLibrary.load_asset("/Hyperdepot/Build_HyperdepotPort")
unreal.get_default_object(port.generated_class()).set_editor_property("mHologramOverrides", [])
unreal.BlueprintEditorLibrary.compile_blueprint(port)
if not unreal.EditorAssetLibrary.save_loaded_asset(port):
    raise RuntimeError("Could not save Build_HyperdepotPort")
if unreal.get_default_object(port.generated_class()).get_editor_property("mHologramOverrides"):
    raise RuntimeError("Build_HyperdepotPort kept its hologram overrides")

# The MAM research tree: one node. The node data is a Blueprint struct, so it is filled in from text with the game's
# own field names (as Hyperpipes' make-assets.py).
X, Y = "X_2_3FF107F84D30EB52DD50898C7D2CAD67", "Y_4_F18C5B824136D7759146338CAA496F0A"
tree = blueprint("ResearchTree_Hyperdepot", unreal.FGResearchTree)
tree_class = tree.generated_class()
tree_defaults = unreal.get_default_object(tree_class)
node_class = unreal.EditorAssetLibrary.load_blueprint_class("/Game/FactoryGame/Schematics/Research/BPD_ResearchTreeNode")
node = unreal.new_object(node_class, outer=tree_defaults, name="HyperdepotNode")
struct = node.get_editor_property("mNodeDataStruct")
struct.import_text("(Schematic_27_3663A42446FDB4387D0C81AFC23E225B=\"/Script/Engine.BlueprintGeneratedClass'/Hyperdepot/Research_Hyperdepot.Research_Hyperdepot_C'\","
                   "Coordinates_23_5A3DE6C040C7026EDEA49E9CE8612292=(%s=3,%s=0))" % (X, Y))
node.set_editor_property("mNodeDataStruct", struct)
if "Research_Hyperdepot" not in node.get_editor_property("mNodeDataStruct").export_text():
    raise RuntimeError("The research node did not take its data")
unreal.FGResearchTree.set_nodes(tree_class, [node])
for name, text in (("mDisplayName", "Hyperdepot"), ("mPreUnlockDisplayName", "Hyperdepot"),
                   ("mPreUnlockDescription", "More out of the Dimensional Depot."),
                   ("mPostUnlockDescription", "Belts in and out of the Dimensional Depot, and an uploader that never backs up.")):
    tree_defaults.set_editor_property(name, text)
unreal.BlueprintEditorLibrary.compile_blueprint(tree)
if not unreal.EditorAssetLibrary.save_loaded_asset(tree):
    raise RuntimeError("Could not save the research tree")
if len(unreal.FGResearchTree.get_nodes(tree.generated_class())) != 1:
    raise RuntimeError("The research tree lost its node")

# The upload key (U): an action, and a child of the game's player keys that maps it. Child contexts are switched on and off
# with their parent and listed in the game's own key settings, which is what makes it rebindable.
def data_asset(name, cls):
    asset = tools.create_asset(name, "/Hyperdepot/Inputs", cls, None)
    if asset is None:
        raise RuntimeError("Could not create " + name)
    return asset


action = data_asset("IA_HyperdepotUpload", unreal.InputAction)
key_settings = unreal.new_object(unreal.load_class(None, "/Script/EnhancedInput.PlayerMappableKeySettings"), outer=action)
key_settings.set_editor_property("Name", "Hyperdepot_Upload")
key_settings.set_editor_property("DisplayName", "Upload crate or vehicle to the Dimensional Depot")
action.set_editor_property("PlayerMappableKeySettings", key_settings)
keys = data_asset("MC_Hyperdepot", unreal.FGChildInputMappingContext)
keys.set_editor_property("mDisplayName", "Hyperdepot")
keys.set_editor_property("mParentContext", unreal.load_asset("/Game/FactoryGame/Inputs/Player/MC_PlayerActions"))
key = unreal.Key()
key.import_text("U")
keys.map_key(action, key)
for asset in (action, keys):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + asset.get_name())
mappings = keys.get_editor_property("mappings")
if "Hyperdepot_Upload" != str(action.get_editor_property("PlayerMappableKeySettings").get_editor_property("Name")):
    raise RuntimeError("The upload key lost its name")
if not keys.get_editor_property("mParentContext") or "U" not in [str(m.get_editor_property("key").export_text()) for m in mappings]:
    raise RuntimeError("The upload key lost its parent or mapping")
unreal.log("Hyperdepot: classes, research tree and upload key created")

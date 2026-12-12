"""Builds the parts Hyperdepot bolts onto the two vanilla buildings, and their icons. Headless Blender 4.3:

    blender -b --factory-startup --python scripts/make-models.py [-- preview-dir]

Output: assets/SM_Hyperdepot{Port,Uploader}.obj (imported by make-assets.py) and assets/icons/. The parts are ours: the
game draws its own meshes beside them. Those are only needed here for the icons: FModel exports in vanilla/, Coffee
Stain's, kept out of git. With preview-dir, also renders each building from four sides.

Everything is in cm in the axes of the game's mesh as Blender imports it, so each part takes the same transform as the
mesh it sits on. Measured there:
  splitter: roof recess floor z 224..233, octagonal, 100 to the flats, rim z 250; input side +X
  uploader: body top z 303..322 for |x| < 135, y 20..280; dish y -170..-30; frame inside |x| 195, top z 427; belt side +Y
Slots: "factory" (the game's shared factory material, by its atlas cells) and "light" (our violet light).
"""
import math
import struct
import sys
import zlib
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parents[1]
VANILLA = ROOT / "vanilla/Exports/FactoryGame/Content/FactoryGame/Buildable/Factory"
VIOLET = (0.36, 0.03, 1.0)  # linear, as PORTAL_GLOW in make-assets.py
# Cells of the game's factory atlas (origin bottom left), inset against mip bleed.
CELLS = {"primary": (.02, .69, .31, .98), "secondary": (.02, .355, .31, .645), "rubber": (.69, .69, .98, .98),
         "grey": (.355, .355, .645, .645), "chrome": (.02, .02, .31, .31), "steel": (.355, .02, .645, .31),
         "amber": (.69, .18, .82, .32), "in": (.85, .18, .90, .32), "out": (.93, .18, .98, .32)}
COLOURS = {"primary": (.62, .20, .035), "secondary": (.05, .055, .065), "rubber": (.02, .02, .02), "grey": (.22, .22, .21),
           "chrome": (.55, .55, .55), "steel": (.012, .012, .013), "amber": (1, .62, .0), "in": (1, .14, 0), "out": (0, 1, .4)}
LIT = {"amber", "in", "out", "portal"}


def add(bm, cell, smooth=False, bevel=0.0):
    """Turns a bmesh into an object with its UVs box-projected into one atlas cell."""
    if bevel:
        edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle(0) > math.radians(25)]
        bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=1, affect="EDGES")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    uv = bm.loops.layers.uv.new("UVMap")
    points = {}
    for face in bm.faces:
        face.smooth = smooth
        axis = max(range(3), key=lambda i: abs(face.normal[i]))
        for loop in face.loops:
            points[loop] = [c for i, c in enumerate(loop.vert.co) if i != axis]
    low = [min(p[i] for p in points.values()) for i in (0, 1)]
    span = max(max(p[i] for p in points.values()) - low[i] for i in (0, 1))
    u0, v0, u1, v1 = CELLS.get(cell, (.1, .1, .9, .9))
    for loop, p in points.items():
        loop[uv].uv = (u0 + (p[0] - low[0]) / span * (u1 - u0), v0 + (p[1] - low[1]) / span * (v1 - v0))
    mesh = bpy.data.meshes.new(cell)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(cell, mesh)
    bpy.context.collection.objects.link(obj)
    mesh.materials.append(bpy.data.materials.get(cell) or bpy.data.materials.new(cell))
    return obj


def box(at, size, cell, bevel=1.0, turn=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1, matrix=Matrix.Translation(at) @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Diagonal((*size, 1)))
    return add(bm, cell, bevel=min(bevel, min(size) * .25))


def lathe(x, y, profile, cell, sides=32, smooth=True):
    """Spins (radius, z) points about the vertical through (x, y). A closed profile makes a ring, an open one that starts
    and ends at radius 0 a solid. Eight sides line up with the octagonal roof."""
    bm = bmesh.new()
    offset = math.pi / sides
    rings = []
    for radius, z in profile:
        if radius == 0:
            rings.append([bm.verts.new((x, y, z))] * sides)
        else:
            rings.append([bm.verts.new((x + radius * math.cos(offset + i * math.tau / sides),
                                        y + radius * math.sin(offset + i * math.tau / sides), z)) for i in range(sides)])
    closed = profile[0][0] != 0
    for a, b in zip(rings, rings[1:] + rings[:1] if closed else rings[1:]):
        for i in range(sides):
            corners = list(dict.fromkeys((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i])))
            if len(corners) > 2:
                bm.faces.new(corners)
    obj = add(bm, cell, smooth=smooth)
    if smooth:
        obj.data.set_sharp_from_angle(angle=math.radians(35))
    return obj


def ring(x, y, inner, outer, low, high, cell, sides=32, chamfer=1.5):
    c = chamfer
    return lathe(x, y, [(inner, low), (outer, low), (outer, high - c), (outer - c, high), (inner + c, high), (inner, high - c)],
                 cell, sides)


def arrow(x, y, z, turn, cell, size=1.0):
    """A flat arrow pointing along +X before turn."""
    bm = bmesh.new()
    shape = [(-11, -4), (0, -4), (0, -11), (12, 0), (0, 11), (0, 4), (-11, 4)]
    face = bm.faces.new([bm.verts.new((px * size, py * size, 0)) for px, py in shape])
    up = bmesh.ops.extrude_face_region(bm, geom=[face])
    bmesh.ops.translate(bm, vec=(0, 0, 1.2), verts=[v for v in up["geom"] if isinstance(v, bmesh.types.BMVert)])
    bmesh.ops.transform(bm, matrix=Matrix.Translation((x, y, z)) @ Matrix.Rotation(turn, 4, "Z"), verts=bm.verts)
    return add(bm, cell)


def tank(length, radius, place, cap="primary", bands=2):
    """The family mark: a glowing violet tube between two caps, with collars and four rods. Built standing at the origin,
    then moved by place."""
    r, parts = radius, []
    parts.append(lathe(0, 0, [(0, 8), (r - 7, 8), (r - 7, length - 8), (0, length - 8)], "portal", 20))
    for z, turn in ((0, 1), (length, -1)):
        parts.append(lathe(0, 0, [(0, z), (r - 5, z), (r, z + turn * 5), (r, z + turn * 22), (0, z + turn * 22)], cap, 20))
        parts.append(ring(0, 0, r - 9, r + 1, *sorted((z + turn * 22, z + turn * 30)), "steel", 20, 1))
    for i in range(bands):
        z = length * (i + 1) / (bands + 1)
        parts.append(ring(0, 0, r - 9, r - 1, z - 5, z + 5, "chrome", 20, 1.5))
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        parts.append(box(((r - 4) * math.cos(a), (r - 4) * math.sin(a), length / 2), (5, 5, length - 40), "steel", 1, a))
    for part in parts:
        part.data.transform(place)


def port():
    """Four depot tanks on the corners, inside the splitter's 4 m square and clear of the belts; and a portal in the roof
    recess, with an arrow in from the input and one out to each output. Nothing above the rim (z 250), so ports stack."""
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        at = Vector((240 * math.cos(a), 240 * math.sin(a), 0))
        tank(228, 25, Matrix.Translation(at + Vector((0, 0, -30))) @ Matrix.Rotation(a, 4, "Z"))
        for z in (-12, 180):  # brackets to the body
            box((218 * math.cos(a), 218 * math.sin(a), z), (40, 34, 12), "steel", 2, a)
    ring(0, 0, 60, 88, 226, 242, "secondary", 8, 3)
    ring(0, 0, 52, 63, 226, 247, "steel", 32, 2)
    ring(0, 0, 47, 53, 226, 244, "portal", 32, 1)
    lathe(0, 0, [(0, 232), (48, 234), (48, 226), (0, 226)], "rubber")
    ring(0, 0, 33, 37, 230, 240, "chrome", 32, 1)
    lathe(0, 0, [(0, 248)] + [(24 * math.sin(a), 232 + 16 * math.cos(a)) for a in (.35, .7, 1.05, 1.4, math.pi / 2)]
          + [(24, 228), (0, 228)], "portal")
    for i in range(4):  # clamps on the diagonals
        a = math.pi / 4 + i * math.pi / 2
        box((70 * math.cos(a), 70 * math.sin(a), 238), (34, 13, 20), "chrome", 2, a)
        box((58 * math.cos(a), 58 * math.sin(a), 246.5), (10, 7, 4), "amber", .5, a)
    for i in range(4):
        a = i * math.pi / 2
        c, s = math.cos(a), math.sin(a)
        box((105 * c, 105 * s, 234), (30, 54, 16), "steel", 2, a)
        if i == 0:  # the input side: belts come in from +X
            arrow(105, 0, 242, math.pi, "in")
        else:
            arrow(105 * c, 105 * s, 242, a, "out")


def uploader():
    """Depot tanks in the bays along both sides of the body, and an overflow hopper on top: what the depot has no room for
    goes to the sink. All inside the frame (|x| 195, z 427)."""
    for side in (-1, 1):
        lie = Matrix.Rotation(-math.pi / 2, 4, "X")  # standing to lying along +Y
        tank(570, 30, Matrix.Translation((side * 161, -285, 100)) @ lie, bands=5)
        tank(300, 34, Matrix.Translation((side * 156, -285, 212)) @ lie, bands=2)
        for y in (-240, -40, 70, 240):
            box((side * 128, y, 100), (44, 14, 16), "steel", 2)
        for y in (-235, -35):
            box((side * 122, y, 212), (30, 14, 18), "steel", 2)
    y, base = 150, 301
    lathe(0, y, [(0, base), (78, base), (78, 334), (0, 334)], "steel", 8, False)
    lathe(0, y, [(66, 332), (80, 332), (128, 408), (128, 416), (116, 416), (116, 408)], "primary", 8, False)
    ring(0, y, 112, 132, 412, 422, "steel", 8, 2)
    ring(0, y, 106, 117, 404, 417, "amber", 8, 1)
    lathe(0, y, [(0, 396), (110, 396), (110, 388), (0, 388)], "rubber", 8, False)
    for i in range(-4, 5):
        box((i * 22, y, 413), (7, 2 * min(106, 148 - abs(i) * 22), 6), "chrome", .8)
    for i in range(8):  # ribs up the funnel
        a = i * math.pi / 4
        rib = box((0, 0, 0), (5, 9, 84), "steel", 1)
        lean = Matrix.Rotation(math.atan2(44, 76), 4, "Y")
        rib.data.transform(Matrix.Translation((0, y, 0)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((98, 0, 370)) @ lean)
    # Duct from the dish to the drain, with violet bands: what the depot has no room for goes this way.
    box((0, 20, 324), (62, 100, 34), "secondary", 4)
    for dy in (2, 24):
        box((0, dy, 324), (66, 8, 38), "portal", 1)
    for x in (-34, 34):
        box((x, 20, 310), (8, 92, 10), "steel", 1.5)
    arrow(0, 48, 341, math.pi / 2, "amber", .9)
    for side in (-1, 1):  # a violet line along each shoulder of the body
        box((side * 108, 150, 325), (10, 250, 8), "steel", 1.5)
        for dy in (-92, 92):
            box((side * 108, 150 + dy, 329), (5, 58, 3), "portal", .6)


def export(name, objects):
    """Joins, splits into the two material slots and writes the OBJ, in cm."""
    copies = []
    for obj in objects:
        copy = obj.copy()
        copy.data = obj.data.copy()
        slot = "light" if obj.data.materials[0].name == "portal" else "factory"
        copy.data.materials[0] = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
        bpy.context.collection.objects.link(copy)
        copies.append(copy)
    bpy.ops.object.select_all(action="DESELECT")
    for copy in copies:
        copy.select_set(True)
    bpy.context.view_layer.objects.active = copies[0]
    bpy.ops.object.join()
    joined = bpy.context.object
    bpy.ops.wm.obj_export(filepath=str(ROOT / "assets" / ("SM_Hyperdepot%s.obj" % name)), export_selected_objects=True,
                          export_materials=True, export_triangulated_mesh=True, forward_axis="Y", up_axis="Z")
    print("MODEL", name, len(joined.data.polygons), "faces", [round(v, 1) for v in joined.dimensions])
    corners = [Vector(c) for c in joined.bound_box]
    if name == "Port" and max(c.z for c in corners) > 250:
        raise RuntimeError("The port's roof part stands above the splitter's rim")
    if name == "Uploader" and max(c.z for c in corners) > 427:
        raise RuntimeError("The hopper stands above the uploader's frame")
    bpy.data.objects.remove(joined, do_unlink=True)


# Rendering: the game's mesh with its own textures plus our part, lit and shot as the game's own icons are.
PINK = (1.0, .30, .95)  # the depot's own glow, linear
# Primary and secondary paint on the game's mesh in its stock icon: the uploader's is shown bare.
STOCK_PAINT = {"Port": ((.62, .20, .035), (.30, .32, .36)), "Uploader": ((.060, .048, .064), (.050, .042, .056))}


def vanilla(glb, textures, paints, glow, scale=100):
    """paints: the primary and secondary colours; glow: the body lights' colour."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(VANILLA / glb))
    for obj in set(bpy.data.objects) - before:
        if obj.type != "MESH":
            continue
        obj.scale = (scale,) * 3
        for material in obj.data.materials:
            material.use_nodes = True
            nodes, links = material.node_tree.nodes, material.node_tree.links
            nodes.clear()
            shader, out = nodes.new("ShaderNodeBsdfPrincipled"), nodes.new("ShaderNodeOutputMaterial")
            links.new(shader.outputs[0], out.inputs[0])

            def image(path, data=True):
                node = nodes.new("ShaderNodeTexImage")
                node.image = bpy.data.images.load(str(VANILLA / (path + ".png")), check_existing=True)
                node.image.alpha_mode = "CHANNEL_PACKED"
                if data:
                    node.image.colorspace_settings.name = "Non-Color"
                return node

            def split(socket):
                node = nodes.new("ShaderNodeSeparateColor")
                links.new(socket, node.inputs[0])
                return node.outputs

            def maths(operation, a, b):
                node = nodes.new("ShaderNodeMath")
                node.operation = operation
                for index, value in enumerate((a, b)):
                    if isinstance(value, (int, float)):
                        node.inputs[index].default_value = value
                    else:
                        links.new(value, node.inputs[index])
                return node.outputs[0]

            def emit(colour, strength):
                shader.inputs["Emission Color"].default_value = (*colour, 1)
                if isinstance(strength, (int, float)):
                    shader.inputs["Emission Strength"].default_value = strength
                else:
                    links.new(strength, shader.inputs["Emission Strength"])
            if "GlowPlane" in material.name:  # a haze over the mouth, strongest in the middle
                uv = split(nodes.new("ShaderNodeTexCoord").outputs["UV"])
                # Distance from the middle, squarish like the mouth: 0 there, 1 where the haze ends.
                far = maths("DIVIDE", maths("POWER", maths("ADD", maths("POWER", maths("ABSOLUTE", maths("SUBTRACT", uv[0], .5), 0), 4),
                                                           maths("POWER", maths("ABSOLUTE", maths("SUBTRACT", uv[1], .5), 0), 4)), .25), .33)
                near = maths("MAXIMUM", maths("SUBTRACT", 1, far), 0)
                emit((1, .08, .75), maths("ADD", .8, maths("MULTIPLY", maths("POWER", near, 1.6), 60)))
                shader.inputs["Base Color"].default_value = (0, 0, 0, 1)
                shader.inputs["Specular IOR Level"].default_value = 0
                links.new(maths("MINIMUM", maths("MULTIPLY", near, 2.2), .97), shader.inputs["Alpha"])
                continue
            if "Window" in material.name:
                emit(PINK, 7.0)
                continue
            if "Monitor" in material.name:
                folder = "CA_SplitterProgrammable/Material/"
                links.new(image(folder + "T_PanelTexture_Alb", False).outputs[0], shader.inputs["Base Color"])
                shader.inputs["Roughness"].default_value = .45
                # The panel texture fills the mesh's U above a half; below it is the screen: the filter's lettering, and a
                # grid with a few cells lit.
                uv = split(nodes.new("ShaderNodeTexCoord").outputs["UV"])
                grid = image(folder + "ProgrammableSplitter_MonitorGrid")
                place = nodes.new("ShaderNodeCombineXYZ")
                links.new(maths("MULTIPLY", uv[0], 2), place.inputs[0])
                links.new(maths("MULTIPLY", uv[1], 2), place.inputs[1])
                links.new(place.outputs[0], grid.inputs[0])
                screen = maths("MULTIPLY", maths("LESS_THAN", uv[0], .5), maths("LESS_THAN", uv[1], .5))
                cells = split(grid.outputs[0])[0]
                emit((1, .42, .03), maths("MULTIPLY", screen, maths("ADD", maths("MULTIPLY", maths("GREATER_THAN", cells, .97), 3),
                                                                     maths("MULTIPLY", cells, .03))))
                continue
            colour, detail = image(textures + "_BC", False).outputs[0], image(textures + "_N").outputs[0]
            masks, reflection = split(image(textures + "_AOMasks").outputs[0]), split(image(textures + "_Refl").outputs[0])
            for channel, paint in zip((1, 2), paints):
                mix = nodes.new("ShaderNodeMix")
                mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
                links.new(masks[channel], mix.inputs[0])
                links.new(colour, mix.inputs[6])
                mix.inputs[7].default_value = (*paint, 1)
                colour = mix.outputs[2]
            links.new(colour, shader.inputs["Base Color"])
            links.new(reflection[0], shader.inputs["Metallic"])
            links.new(reflection[1], shader.inputs["Roughness"])
            # Unreal's normal maps have green pointing the other way.
            parts, flipped, bump = split(detail), nodes.new("ShaderNodeCombineColor"), nodes.new("ShaderNodeNormalMap")
            links.new(parts[0], flipped.inputs[0])
            links.new(maths("SUBTRACT", 1, parts[1]), flipped.inputs[1])
            flipped.inputs[2].default_value = 1
            links.new(flipped.outputs[0], bump.inputs["Color"])
            links.new(bump.outputs[0], shader.inputs["Normal"])
            emit(glow, maths("MULTIPLY", reflection[2], 4))


def shade_ours():
    for cell in [*COLOURS, "portal"]:
        material = bpy.data.materials.get(cell)
        if not material:
            continue
        colour = COLOURS.get(cell, VIOLET)
        material.use_nodes = True
        shader = material.node_tree.nodes["Principled BSDF"]
        shader.inputs["Base Color"].default_value = (*(c * (.3 if cell in LIT else 1) for c in colour), 1)
        shader.inputs["Metallic"].default_value = .8 if cell in ("chrome", "steel", "grey") else .2
        shader.inputs["Roughness"].default_value = .4
        if cell in LIT:
            shader.inputs["Emission Color"].default_value = (*colour, 1)
            shader.inputs["Emission Strength"].default_value = 1.1


# Sun lights: energy, size in radians, colour, and where from (towards the camera, its left, up).
LIGHTS = ((14.0, .6, (.93, .96, 1), (.1, 1, 1.1)), (1.6, .8, (.85, .9, 1), (.6, -1, .6)), (3.5, .5, (.85, .92, 1), (-1, .3, .9)),
          (1.1, 1.0, (.85, .88, 1), (1, .2, .35)))


def render(path, low, high, direction, size, stock=None):
    scene = bpy.context.scene
    centre, span = (low + high) / 2, (high - low).length
    for obj in [o for o in scene.objects if o.type in ("CAMERA", "LIGHT")]:
        bpy.data.objects.remove(obj, do_unlink=True)

    def aim(obj, at):
        obj.location = centre + Vector(at).normalized() * span * 2.4
        obj.rotation_euler = (centre - obj.location).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(obj)
    front, up = Vector((direction[0], direction[1], 0)).normalized(), Vector((0, 0, 1))
    left = Vector((front[1], -front[0], 0))  # as seen by the camera
    for energy, angle, tint, at in LIGHTS:
        at = front * at[0] + left * at[1] + up * at[2]
        light = bpy.data.objects.new("light", bpy.data.lights.new("light", "SUN"))
        light.data.energy, light.data.angle, light.data.color = energy, angle, tint
        aim(light, at)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens, camera.data.clip_end = 85, 10000
    aim(camera, direction)
    scene.camera = camera
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    for obj in scene.objects:
        obj.select_set(obj.type == "MESH")
    scene.render.resolution_x = scene.render.resolution_y = size
    if stock:
        stock_camera(camera, stock)
    else:
        fit(camera, low, high)
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


# The stock icons' camera, found by fitting the game's mesh to the outlines of both (under 1 px off): a corner 45 degrees
# round, 17 down, 22.3 degrees wide, the building filling the icon's width and centred in its height.
STOCK_ANGLE, STOCK_WIDTH = math.radians(17), math.radians(22.3)
CORNER = {"Port": -45, "Uploader": 135}


def stock_camera(camera, objects):
    """Slides the camera until the objects' outline fills the width, as the stock icons do."""
    camera.data.angle = STOCK_WIDTH
    turn = camera.matrix_world.to_quaternion()
    back, half = turn.inverted(), math.tan(STOCK_WIDTH / 2)
    points = [back @ (o.matrix_world @ v.co) for o in objects for v in o.data.vertices]
    # Seen from (x, y, z) every point must satisfy |px - x| <= half * (z - pz): the tightest left and right give x and z.
    right, left = max(p.x + half * p.z for p in points), max(-p.x + half * p.z for p in points)
    x, z = (right - left) / 2, (right + left) / (2 * half)
    low, high = -1e6, 1e6
    for _ in range(60):
        y = (low + high) / 2
        top, bottom = max((p.y - y) / (z - p.z) for p in points), min((p.y - y) / (z - p.z) for p in points)
        low, high = (y, high) if top + bottom > 0 else (low, y)
    if max(top, -bottom) > half:
        raise RuntimeError("Taller than it is wide: the icon would be cut off")
    camera.location = turn @ Vector((x, y, z))


def fit(camera, low, high):
    """Moves the camera back until the bounds just fit the square frame."""
    forward = camera.matrix_world.to_quaternion() @ Vector((0, 0, -1))
    back, half = camera.matrix_world.to_quaternion().inverted(), math.tan(math.atan(18 / camera.data.lens)) * 1.08
    corners = [back @ (Vector((x, y, z)) - (low + high) / 2) for x in (low.x, high.x) for y in (low.y, high.y) for z in (low.z, high.z)]
    distance = max(max(abs(c.x), abs(c.y)) / half + c.z for c in corners)
    camera.location = (low + high) / 2 - forward * distance


def flat_texture(name, rgba):
    """A 16 px PNG of one colour, for the light's material."""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    (ROOT / "assets" / (name + ".png")).write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 16, 16, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress((b"\0" + bytes(rgba) * 16) * 16)) + chunk(b"IEND", b""))


# As the game's factory material reads them: colour; metallic, roughness, light; AO, primary and secondary paint; normal.
for kind, rgba in (("BC", (163, 50, 255, 255)), ("Refl", (0, 128, 255, 255)), ("AOMasks", (255, 0, 0, 255)), ("N", (128, 128, 255, 255))):
    flat_texture("T_HyperdepotLight_" + kind, rgba)
BUILDINGS = {"Port": (port, ["CA_SplitterProgrammable/Mesh/SM_ProgSplitter_01.glb"],
                      "CA_SplitterProgrammable/Textures/TX_SplitterProgrammable"),
             "Uploader": (uploader, ["CentralStorage/Mesh/SM_CentralStorage_01.glb", "CentralStorage/Mesh/SM_GlowFogPlane_01.glb"],
                          "CentralStorage/Texture/TX_CentralStorage")}
preview = Path(sys.argv[sys.argv.index("--") + 1]) if "--" in sys.argv else None
for name, (build, meshes, textures) in BUILDINGS.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build()
    export(name, [o for o in bpy.data.objects if o.type == "MESH"])
    if not VANILLA.is_dir():
        print("No vanilla/ export: kept the icons in assets/icons")
        continue
    shade_ours()
    for mesh in meshes:
        vanilla(mesh, textures, STOCK_PAINT[name], VIOLET)
    scene = bpy.context.scene
    scene.render.engine, scene.cycles.device, scene.cycles.use_denoising = "CYCLES", "CPU", False
    scene.cycles.samples, scene.render.film_transparent = 96 if preview else 768, True
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.world = bpy.data.worlds.new("world")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.10, .12, .19, 1)
    bpy.context.view_layer.update()
    game = [o for o in scene.objects if o.type == "MESH" and o.name.startswith("SM_")]
    body = next(o for o in game if not o.name.startswith("SM_Glow"))
    azimuth = math.radians(CORNER[name])
    angle = (math.cos(azimuth), math.sin(azimuth), math.tan(STOCK_ANGLE))
    corners = [o.matrix_world @ Vector(c) for o in [body] for c in o.bound_box]
    low, high = (Vector([f(c[i] for c in corners) for i in range(3)]) for f in (min, max))
    if preview:
        for i, direction in enumerate(((1, -1, .7), (-1, 1.2, .9), (.01, .3, 1), (1, .1, .25))):
            render(preview / ("%s_%d.png" % (name, i)), low, high, direction, 640)
        for obj in scene.objects:  # the game's mesh alone, to hold against its icon
            obj.hide_render = obj.type == "MESH" and obj not in game
        render(preview / (name + "_stock.png"), low, high, angle, 512, [body])
    else:
        for size in (1024, 512, 256):  # the largest is for the banner and logo (scripts/make-banner.mjs)
            path = ROOT / "docs/media" / ("render-%s.png" % name.lower()) if size == 1024 else ROOT / "assets/icons" / ("T_Hyperdepot%s_%d.png" % (name, size))
            render(path, low, high, angle, size, [o for o in scene.objects if o.type == "MESH" and not o.name.startswith("SM_Glow")])

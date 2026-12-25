"""Builds the phone controls: a left stick and five buttons, as the touch interface TI_Kawa.

The engine draws and reads the controls itself (Config/DefaultInput.ini > DefaultTouchInterface) and
sends them as gamepad keys, which Kawa already answers to. The camera is turned by dragging on the
rest of the screen (Source/Newroz/TouchLook). The button icons are drawn here, so there is no licence
to track.

Run it in the editor: Tools > Execute Python Script, or
UnrealEditor-Cmd Newroz.uproject -run=pythonscript -script=Araclar/build_touch.py
Outside the editor (plain python3) it only writes the PNG files, which is enough to look at them.
"""
import math
import os
import struct
import zlib

try:
    import unreal
except ImportError:
    unreal = None

FOLDER = "/Game/Arayuz/Dokunmatik"
SIZE = 128
SQRT2 = math.sqrt(2)

# name: (gamepad key Kawa maps the action to, centre from the bottom-right corner, diameter), in the
# engine's design pixels. Jump sits under the thumb and the rest fan out around it.
BUTTONS = {
    "Jump": ("Gamepad_FaceButton_Bottom", (-130, -130), 130),
    "Strike": ("Gamepad_FaceButton_Left", (-290, -130), 105),
    "Roll": ("Gamepad_FaceButton_Right", (-243, -243), 105),
    "Interact": ("Gamepad_FaceButton_Top", (-130, -290), 105),
    "Run": ("Gamepad_LeftThumbstick", (-430, -115), 95),
}


def segment(x, y, ax, ay, bx, by):
    """Distance from a point to a line segment."""
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(x - ax - t * dx, y - ay - t * dy)


def box(x, y, cx, cy, hx, hy):
    """Signed distance to an axis-aligned box."""
    qx, qy = abs(x - cx) - hx, abs(y - cy) - hy
    return math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0)


# Each glyph is a signed distance in a square from -1 to 1 with y down; negative is inside.
def jump(x, y):
    head = max(y + 0.02, (abs(x) * 0.55 - (y + 0.58) * 0.5) / 0.74)
    return min(head, box(x, y, 0, 0.24, 0.15, 0.28))


def run(x, y):
    chevron = lambda ox: min(segment(x, y, ox - 0.2, -0.38, ox + 0.18, 0), segment(x, y, ox + 0.18, 0, ox - 0.2, 0.38))
    return min(chevron(-0.18), chevron(0.22)) - 0.075


def interact(x, y):
    r = math.hypot(x, y)
    return min(r - 0.17, abs(r - 0.42) - 0.055)


def strike(x, y):
    # A hammer leaning to the right: turn the square by 45 degrees and draw it upright
    u, v = (x - y) / SQRT2, (x + y) / SQRT2
    return min(box(u, v, 0.02, -0.36, 0.34, 0.15), box(u, v, 0.02, 0.2, 0.065, 0.42))


def roll(x, y):
    r, turn = math.hypot(x, y), math.degrees(math.atan2(y, x)) % 360
    # Three quarters of a ring, open at the top right, where the arrowhead closes the turn
    ring = abs(r - 0.4) - 0.07 if turn > 20 else segment(x, y, 0.4, 0.0, 0.4 * math.cos(math.radians(20)), 0.4 * math.sin(math.radians(20))) - 0.07
    if 270 < turn < 360:
        ring = math.hypot(x, y + 0.4) - 0.07
    head = max(box(x, y, 0.08, -0.4, 0.2, 0.24), (abs(y + 0.4) * 0.64 + (x - 0.26) * 0.77))
    return min(ring, head)


GLYPHS = {"Jump": jump, "Run": run, "Interact": interact, "Strike": strike, "Roll": roll}


def cover(distance, pixel):
    """How much of a pixel a shape covers, from its signed distance: the soft edge."""
    return max(0.0, min(1.0, 0.5 - distance / pixel))


def icon(glyph):
    """A dark disc with a pale ring and the glyph on it, as RGBA rows."""
    pixel = 2.0 / SIZE
    rows = []
    for j in range(SIZE):
        row = bytearray()
        for i in range(SIZE):
            x, y = (i + 0.5) * pixel - 1, (j + 0.5) * pixel - 1
            r = math.hypot(x, y)
            disc = cover(r - 0.95, pixel)
            mark = max(cover(glyph(x / 0.78, y / 0.78) * 0.78, pixel), cover(abs(r - 0.9) - 0.035, pixel) * 0.8)
            # Basalt behind, limestone in front: the game's two stones
            alpha = disc * (0.5 + 0.45 * mark)
            shade = mark / max(0.5 + 0.45 * mark, 1e-6) * 0.95
            row += bytes((round(22 + (236 - 22) * shade), round(20 + (226 - 20) * shade), round(18 + (205 - 18) * shade), round(alpha * 255)))
        rows.append(bytes(row))
    return rows


def write_png(path, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    raw = b"".join(b"\x00" + row for row in rows)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def draw(folder):
    os.makedirs(folder, exist_ok=True)
    paths = {}
    for name, glyph in GLYPHS.items():
        paths[name] = os.path.join(folder, f"T_Touch{name}.png")
        write_png(paths[name], icon(glyph))
    return paths


def saved(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        # Usually a read-only file: Git LFS keeps assets locked until `git lfs lock`
        raise RuntimeError(f"{asset.get_name()} could not be saved")


def import_icon(name, path):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("factory", unreal.TextureFactory())
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", f"T_Touch{name}")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(f"{FOLDER}/T_Touch{name}")
    # The import records the source file's full path, which would commit the home folder of whoever ran this
    texture.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(path), 0, "")
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("never_stream", True)
    saved(texture)
    return texture


def key(name):
    k = unreal.Key()
    k.set_editor_property("key_name", name)
    return k


def control(**properties):
    c = unreal.TouchInputControl()
    for name, value in properties.items():
        c.set_editor_property(name, value)
    return c


def build_interface(icons):
    path = f"{FOLDER}/TI_Kawa"
    engine = unreal.load_asset("/Engine/MobileResources/HUD/DefaultVirtualJoysticks")
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        # The engine has no script factory for touch interfaces, so its own is copied and rewritten
        unreal.EditorAssetLibrary.duplicate_asset(engine.get_path_name().split(".")[0], path)
    interface = unreal.load_asset(path)
    stick = engine.get_editor_property("controls")[0]
    controls = [control(
        image1=stick.get_editor_property("image1"), image2=stick.get_editor_property("image2"),
        center=unreal.Vector2D(165, -165), visual_size=unreal.Vector2D(210, 210), thumb_size=unreal.Vector2D(100, 100),
        interaction_size=unreal.Vector2D(300, 300), input_scale=unreal.Vector2D(1, 1),
        main_input_key=key("Gamepad_LeftX"), alt_input_key=key("Gamepad_LeftY"))]
    for name, (button, centre, size) in BUTTONS.items():
        # Only a background: the engine moves a button's thumb image with the finger
        controls.append(control(
            treat_as_button=True, image2=icons[name], center=unreal.Vector2D(*centre), visual_size=unreal.Vector2D(size, size),
            interaction_size=unreal.Vector2D(size + 14, size + 14), input_scale=unreal.Vector2D(1, 1), main_input_key=key(button)))
    interface.set_editor_property("controls", controls)
    # Without this every control jumps under the finger that touches it, and buttons wander
    interface.set_editor_property("prevent_recenter", True)
    interface.set_editor_property("inactive_opacity", 0.55)
    saved(interface)


def main():
    if unreal is None:
        for name, path in draw(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Touch")).items():
            print(name, path)
        return
    folder = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Touch")
    build_interface({name: import_icon(name, path) for name, path in draw(folder).items()})
    unreal.log_warning("Newroz: touch controls are ready.")


main()

"""Synthesises the game's first sounds and imports them into /Game/Sesler.

Footsteps follow the web version's recipe (web-surum: src/audio/Audio.ts, step): a short burst of
filtered noise, sharp and clicking on stone, dull on earth. The wind is new: band-passed noise with
slow gusts, made to loop. Nothing is recorded, so there is no licence to track.

Run it in the editor: Tools > Execute Python Script, or
UnrealEditor-Cmd Newroz.uproject -run=pythonscript -script=Araclar/build_audio.py
Outside the editor (plain python3) it only writes the WAV files, which is enough to inspect them.
"""
import math
import os
import random
import struct
import wave

try:
    import unreal
except ImportError:
    unreal = None

RATE = 44100
FOLDER = "/Game/Sesler"
VARIATIONS = 4
WIND_SECONDS = 8.0
# The loop's end is blended into its start over this long, so the seam cannot be heard
WIND_BLEND = 1.0


def biquad(kind, freq, q):
    """Coefficients of the Web Audio biquad the recipe was written for (RBJ cookbook)."""
    w = 2 * math.pi * freq / RATE
    alpha = math.sin(w) / (2 * q)
    cos = math.cos(w)
    if kind == "bandpass":
        b = (alpha, 0.0, -alpha)
    else:
        b = ((1 - cos) / 2, 1 - cos, (1 - cos) / 2)
    a0 = 1 + alpha
    return [x / a0 for x in b], (-2 * cos / a0, (1 - alpha) / a0)


def filtered(samples, kind, freq, q):
    (b0, b1, b2), (a1, a2) = biquad(kind, freq, q)
    out, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    for x in samples:
        y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x1, x2, y1, y2 = x, x1, y, y1
        out.append(y)
    return out


def ramp(t, t0, v0, t1, v1):
    """Web Audio's exponentialRampToValueAtTime between two points."""
    return v0 * (v1 / v0) ** ((t - t0) / (t1 - t0))


def normalised(samples, peak):
    top = max(abs(s) for s in samples)
    return [s * peak / top for s in samples]


def step(rng, stone):
    length = 0.075 if stone else 0.12
    count = int((length + 0.02) * RATE)
    noise = [rng.uniform(-1, 1) for _ in range(count)]
    if stone:
        body = filtered(noise, "bandpass", 1500 + rng.random() * 500, 1.1)
    else:
        body = filtered(noise, "lowpass", 520 + rng.random() * 160, 0.707)
    out = []
    for i, s in enumerate(body):
        t = i / RATE
        gain = ramp(t, 0, 0.0001, 0.006, 1.0) if t < 0.006 else ramp(min(t, length), 0.006, 1.0, length, 0.0001)
        out.append(s * gain)
    if stone:
        # The dull knock of the heel that follows the click on stone
        phase = 0.0
        for i in range(min(count, int(0.08 * RATE))):
            t = i / RATE
            phase += 2 * math.pi * ramp(min(t, 0.06), 0, 140, 0.06, 70) / RATE
            out[i] += 0.6 * math.sin(phase) * ramp(min(t, 0.07), 0, 1.0, 0.07, 0.0001)
    return normalised(out, 0.8)


def wind(rng):
    count = int((WIND_SECONDS + WIND_BLEND) * RATE)
    out, low, band, soft = [], 0.0, 0.0, 0.0
    # One-pole low-pass at 1.2 kHz after the band: without it the wide band lets hiss through
    smooth = 1 - math.exp(-2 * math.pi * 1200 / RATE)
    for i in range(count):
        # Every rate below fits the loop a whole number of times, so the gusts line up at the seam
        turn = 2 * math.pi * i / (WIND_SECONDS * RATE)
        centre = 420 + 200 * math.sin(turn) + 90 * math.sin(3 * turn + 1.0)
        gust = 0.62 + 0.28 * math.sin(2 * turn + 0.5) + 0.1 * math.sin(5 * turn + 2.0)
        # State-variable filter: its centre can move every sample without clicks
        f = 2 * math.sin(math.pi * centre / RATE)
        high = rng.uniform(-1, 1) - low - 0.5 * band
        band += f * high
        low += f * band
        soft += smooth * (band - soft)
        out.append(soft * gust)
    blend = int(WIND_BLEND * RATE)
    loop = out[:int(WIND_SECONDS * RATE)]
    for i in range(blend):
        k = i / blend
        # Equal-power blend: noise is uncorrelated, a straight blend would dip in the middle
        loop[i] = out[i] * math.sin(k * math.pi / 2) + out[len(loop) + i] * math.cos(k * math.pi / 2)
    return normalised(loop, 0.5)


def write_wav(path, samples):
    with wave.open(path, "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(b"".join(struct.pack("<h", round(max(-1.0, min(1.0, s)) * 32767)) for s in samples))


def synthesise(folder):
    """Writes every sound into folder and returns {asset name: path}. The seed keeps reruns identical."""
    rng = random.Random(359)
    os.makedirs(folder, exist_ok=True)
    sounds = {}
    for stone, name in ((True, "Stone"), (False, "Earth")):
        for i in range(VARIATIONS):
            sounds[f"S_Step{name}_{i}"] = step(rng, stone)
    sounds["S_Wind"] = wind(rng)
    paths = {}
    for name, samples in sounds.items():
        paths[name] = os.path.join(folder, name + ".wav")
        write_wav(paths[name], samples)
    return paths


def import_sound(name, path):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("factory", unreal.SoundFactory())
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound = unreal.load_asset(f"{FOLDER}/{name}")
    # The import records the source file's full path, which would commit the home folder of whoever ran this
    sound.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(path), 0, "")
    sound.set_editor_property("looping", name == "S_Wind")
    if not unreal.EditorAssetLibrary.save_loaded_asset(sound):
        # Usually a read-only file: Git LFS keeps assets locked until `git lfs lock`
        raise RuntimeError(f"{name} could not be saved")


def main():
    if unreal is None:
        for name, path in synthesise(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Audio")).items():
            print(name, path)
        return
    saved = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
    for name, path in synthesise(os.path.join(saved, "Audio")).items():
        import_sound(name, path)
    unreal.log("Newroz: sounds are ready.")


main()

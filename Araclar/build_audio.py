"""Synthesises the game's sounds and imports them into /Game/Sesler.

Footsteps, the fire, the crowd and the hammer follow the web version's recipes (web-surum:
src/audio/Audio.ts): filtered noise and a few oscillators. The wind and the river are new, built the
same way. Nothing is recorded, so there is no licence to track.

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
# A loop's end is blended into its start over this long, so the seam cannot be heard
LOOP_BLEND = 1.0
LOOPS = ("S_Wind", "S_Fire", "S_Crowd", "S_Water", "S_Rain")


def biquad(kind, freq, q, gain_db=0.0):
    """Coefficients of the Web Audio biquad the recipe was written for (RBJ cookbook)."""
    w = 2 * math.pi * freq / RATE
    alpha = math.sin(w) / (2 * q)
    cos = math.cos(w)
    if kind == "peaking":
        # gain_db lifts the band around freq and leaves the rest alone
        lift = 10 ** (gain_db / 40)
        a0 = 1 + alpha / lift
        return [(1 + alpha * lift) / a0, -2 * cos / a0, (1 - alpha * lift) / a0], (-2 * cos / a0, (1 - alpha / lift) / a0)
    if kind == "bandpass":
        b = (alpha, 0.0, -alpha)
    elif kind == "highpass":
        b = ((1 + cos) / 2, -(1 + cos), (1 + cos) / 2)
    else:
        b = ((1 - cos) / 2, 1 - cos, (1 - cos) / 2)
    a0 = 1 + alpha
    return [x / a0 for x in b], (-2 * cos / a0, (1 - alpha) / a0)


def filtered(samples, kind, freq, q, gain_db=0.0):
    (b0, b1, b2), (a1, a2) = biquad(kind, freq, q, gain_db)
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
    count = int((WIND_SECONDS + LOOP_BLEND) * RATE)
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
    return normalised(looped(out), 0.5)


def looped(samples):
    """Folds the last LOOP_BLEND seconds into the start, leaving a clip that repeats without a seam."""
    blend = int(LOOP_BLEND * RATE)
    loop = samples[:len(samples) - blend]
    for i in range(blend):
        k = i / blend
        # Equal-power blend: noise is uncorrelated, a straight blend would dip in the middle
        loop[i] = samples[i] * math.sin(k * math.pi / 2) + samples[len(loop) + i] * math.cos(k * math.pi / 2)
    return loop


def swell(i, seconds, parts):
    """1 plus slow sines, each (cycles per loop, depth, phase): whole cycles, so a loop stays in step."""
    turn = 2 * math.pi * i / (seconds * RATE)
    return 1 + sum(depth * math.sin(cycles * turn + phase) for cycles, depth, phase in parts)


def fire(rng):
    seconds = 4.0
    count = int((seconds + LOOP_BLEND) * RATE)
    # Mostly a low hiss, with one sample in fifty at full strength: those are the crackles
    noise = [rng.uniform(-1, 1) * (1.0 if rng.random() < 0.02 else 0.15) for _ in range(count)]
    return normalised(looped(filtered(noise, "bandpass", 1800, 1.0)), 0.6)


def crowd(rng):
    seconds = 6.0
    count = int((seconds + LOOP_BLEND) * RATE)
    pink, b0, b1, b2 = [], 0.0, 0.0, 0.0
    for _ in range(count):
        w = rng.uniform(-1, 1)
        b0 = 0.997 * b0 + w * 0.029591
        b1 = 0.985 * b1 + w * 0.032534
        b2 = 0.95 * b2 + w * 0.048056
        pink.append((b0 + b1 + b2 + w * 0.05) * 2.2)
    # Pink noise narrowed to the band of speech, with a gain that wavers at the pace of syllables
    voices = filtered(filtered(pink, "bandpass", 520, 0.9), "peaking", 1100, 1.0, 6.0)
    murmur = [v * 0.6 * swell(i, seconds, ((22, 0.37, 0.0), (32, 0.25, 1.3), (8, 0.17, 2.1))) for i, v in enumerate(voices)]
    return normalised(looped(murmur), 0.5)


def water(rng):
    seconds = 8.0
    count = int((seconds + LOOP_BLEND) * RATE)
    noise = [rng.uniform(-1, 1) for _ in range(count)]
    # A wide river: a low body with a brighter rush on top, each drifting a little on its own
    body = filtered(noise, "lowpass", 380, 0.707)
    rush = filtered(noise, "bandpass", 1700, 0.7)
    flow = [b * 1.6 * swell(i, seconds, ((1, 0.12, 0.0), (3, 0.08, 1.0))) + r * 0.5 * swell(i, seconds, ((2, 0.15, 2.0), (5, 0.1, 0.4)))
            for i, (b, r) in enumerate(zip(body, rush))]
    return normalised(looped(flow), 0.5)


def rain():
    """Steady rain on stone: a broad hiss, with the patter of single drops close by on top of it."""
    rng = random.Random(38)
    seconds = 6.0
    count = int((seconds + LOOP_BLEND) * RATE)
    hiss = filtered(filtered([rng.uniform(-1, 1) for _ in range(count)], "highpass", 1400, 0.7), "lowpass", 7000, 0.7)
    patter = [0.0] * count
    for _ in range(int(seconds * 55)):
        at = rng.randrange(count - 400)
        loud = rng.uniform(0.3, 1.0)
        for k in range(int(rng.uniform(60, 220))):
            patter[at + k] += rng.uniform(-1, 1) * loud * math.exp(-k / 35)
    patter = filtered(patter, "bandpass", 3200, 0.8)
    mix = [h * 0.55 * swell(i, seconds, ((3, 0.12, 0.0), (7, 0.08, 1.1))) + d * 0.9 for i, (h, d) in enumerate(zip(hiss, patter))]
    return normalised(looped(mix), 0.5)


def hammer():
    """One blow on the anvil: three partials that fall in pitch as the ring dies."""
    waves = {"triangle": lambda p: 2 / math.pi * math.asin(math.sin(p)), "square": lambda p: 1.0 if math.sin(p) >= 0 else -1.0, "sine": math.sin}
    parts = ((1180, 300, "triangle"), (2450, 620, "square"), (3900, 1400, "sine"))
    phases = [0.0] * len(parts)
    out = []
    for i in range(int(0.36 * RATE)):
        t = i / RATE
        s = 0.0
        for n, (start, end, shape) in enumerate(parts):
            phases[n] += 2 * math.pi * ramp(min(t, 0.2), 0, start, 0.2, end) / RATE
            s += waves[shape](phases[n])
        out.append(s * ramp(min(t, 0.35), 0, 1.0, 0.35, 0.0001))
    return normalised(out, 0.8)


def drum(low):
    """One davul stroke: the deep 'dum' of the mallet on the low skin, or the thin 'tek' of the switch on the high one."""
    rng = random.Random(28 if low else 29)
    seconds, start, end, fall = (0.34, 150, 58, 0.09) if low else (0.11, 420, 300, 0.03)
    phase = 0.0
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        phase += 2 * math.pi * ramp(min(t, fall), 0, start, fall, end) / RATE
        skin = math.sin(phase) * math.exp(-t / (0.085 if low else 0.018))
        # The stick's own click, gone within a few milliseconds
        click = (rng.random() * 2 - 1) * math.exp(-t / (0.004 if low else 0.009))
        out.append(skin + click * (0.25 if low else 0.7))
    out = filtered(out, "lowpass", 900, 0.7) if low else filtered(out, "highpass", 500, 0.7)
    return normalised(out, 0.85 if low else 0.6)


def wing():
    """One slow beat of a very large wing: a breath of air that swells, drops in pitch and trails off."""
    rng = random.Random(16)
    seconds = 1.15
    low = band = 0.0
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        f = 2 * math.sin(math.pi * ramp(t, 0, 520, seconds, 130) / RATE)
        high = rng.uniform(-1, 1) - low - 0.9 * band
        band += f * high
        low += f * band
        # The feathers flutter a little as the air leaves them
        flutter = 1 + 0.16 * math.sin(2 * math.pi * 19 * t) * math.exp(-((t - 0.45) / 0.2) ** 2)
        out.append((band + 0.7 * low) * min(1.0, t / 0.28) ** 2 * flutter * math.exp(-max(0.0, t - 0.3) / 0.2) * min(1.0, (seconds - t) / 0.1))
    return normalised(out, 0.7)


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
    sounds["S_Fire"] = fire(rng)
    sounds["S_Crowd"] = crowd(rng)
    sounds["S_Water"] = water(rng)
    sounds["S_Hammer"] = hammer()
    sounds["S_Rain"] = rain()
    sounds["S_Dum"] = drum(True)
    sounds["S_Tek"] = drum(False)
    sounds["S_Wing"] = wing()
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
    # The volume sliders in the settings act on these two classes (Araclar/sesleri_kur.py makes them)
    group = "SC_Ortam" if name in LOOPS else "SC_Efekt"
    sound.set_editor_property("sound_class_object", unreal.load_asset(f"{FOLDER}/{group}"))
    if name in LOOPS:
        sound.set_editor_property("looping", True)
        # A loop out of earshot must keep its place and come back, not stop for good
        sound.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
    if not unreal.EditorAssetLibrary.save_loaded_asset(sound):
        # Usually a read-only file: Git LFS keeps assets locked until `git lfs lock`
        raise RuntimeError(f"{name} could not be saved")


def main():
    if unreal is None:
        for name, path in synthesise(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Audio")).items():
            print(name, path)
        return
    saved = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
    # NEWROZ_SESLER=S_Dum,S_Tek imports only those, so adding a sound does not rewrite every asset
    only = [name for name in os.environ.get("NEWROZ_SESLER", "").split(",") if name]
    for name, path in synthesise(os.path.join(saved, "Audio")).items():
        if not only or name in only:
            import_sound(name, path)
    unreal.log("Newroz: sounds are ready.")


main()

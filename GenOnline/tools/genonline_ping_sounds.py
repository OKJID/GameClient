# Synthesizes the four map ping sounds of the shared data into GenOnline/data/core/Data/Audio/Sounds, as 16 bit mono WAV.
# They are new sounds built from the measured recipes of three retail interface sounds, with no retail audio in them:
# the warning buzzer is 700 Hz with harmonics at 29% and 11% and a 20 Hz flutter, the radar ping is 1550 Hz and gone in
# 30 ms with an echo every 200 ms, and the communicator call is an 1800 Hz burst with 3450 and 4875 Hz and 6150 Hz chirps.
# Each ping has its own pitch range, rhythm and shape, so allies tell them apart without looking.
# GenOnlinePings.ini in Data/INI/SoundEffects names them. Run it from anywhere: python GenOnline/tools/genonline_ping_sounds.py
import math
import os
import struct
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "data", "core", "Data", "Audio", "Sounds")
RATE = 22050
PEAK = 0.7


def tone(seconds, partials, attack=0.015, release=0.02, decay=None, flutter=0.0, glide=1.0):
    # A sum of (hz, weight) partials. decay fades it from the start as a struck tone, flutter is the rate of the buzzer
    # tremolo in Hz, and glide is the pitch ratio reached at the end.
    n = int(RATE * seconds)
    out = []
    phase = [0.0] * len(partials)
    for i in range(n):
        t = i / float(RATE)
        env = min(1.0, t / attack, (seconds - t) / release)
        if decay:
            env *= math.exp(-t / decay)
        if flutter:
            env *= 0.675 + 0.325 * math.cos(2 * math.pi * flutter * t)
        bend = glide ** (t / seconds)
        v = 0.0
        for k, (hz, weight) in enumerate(partials):
            phase[k] += 2 * math.pi * hz * bend / RATE
            v += weight * math.sin(phase[k])
        out.append(v * env)
    return out


def mix(base, layer, at, gain=1.0):
    start = int(RATE * at)
    if len(base) < start + len(layer):
        base.extend([0.0] * (start + len(layer) - len(base)))
    for i, v in enumerate(layer):
        base[start + i] += v * gain
    return base


def buzzer(hz):
    return [(hz, 1.0), (hz * 2.07, 0.29), (hz * 3.07, 0.11), (hz * 4.1, 0.05)]


def ping(hz):
    return [(hz, 1.0), (hz * 2.016, 0.12), (hz * 1.66, 0.07)]


def comm(hz):
    return [(hz, 1.0), (hz * 1.917, 0.52), (hz * 2.708, 0.37), (hz * 1.194, 0.24)]


CHIRP = [(6150, 1.0), (8275, 0.23)]


def danger():
    # the lowest and longest: two heavy flutter pulses falling a fifth
    out = []
    mix(out, tone(0.22, buzzer(700), flutter=20), 0.0)
    mix(out, tone(0.34, buzzer(467), flutter=20, release=0.06), 0.27)
    return out


def enemy_missing():
    # sparse and pure: one ping, a pause, a ping a fourth higher, echoes trailing off
    out = []
    mix(out, tone(0.25, ping(1550), attack=0.002, decay=0.035), 0.0)
    mix(out, tone(0.3, ping(2070), attack=0.002, decay=0.045), 0.26)
    for k, gain in ((1, 0.33), (2, 0.12), (3, 0.05)):
        mix(out, tone(0.3, ping(2070), attack=0.004, decay=0.045), 0.26 + 0.2 * k, gain)
    return out


def assist():
    # fast and insistent: a rapid triplet on one note, a jump up, then the small chirps
    out = []
    for k in range(3):
        mix(out, tone(0.04, comm(1800), attack=0.006, release=0.01), 0.06 * k)
    mix(out, tone(0.11, comm(2400), attack=0.008, release=0.03), 0.19)
    for k in range(2):
        mix(out, tone(0.035, CHIRP, attack=0.008, release=0.012), 0.34 + 0.08 * k, 0.4)
    return out


def on_my_way():
    # the only smooth one: a single soft upward sweep, with no steps and no chirps
    return tone(0.2, [(1000, 1.0), (2000, 0.18), (3000, 0.06)], attack=0.02, release=0.07, glide=1.9)


def write(name, samples):
    samples = samples + [0.0] * int(RATE * 0.02)
    peak = max(abs(v) for v in samples) or 1.0
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(v / peak * PEAK * 32767)) for v in samples))


def main():
    os.makedirs(OUT, exist_ok=True)
    write("gopingdanger", danger())
    write("gopingmissing", enemy_missing())
    write("gopingassist", assist())
    write("gopingonmyway", on_my_way())


if __name__ == "__main__":
    main()

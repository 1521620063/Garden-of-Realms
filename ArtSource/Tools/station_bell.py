"""Synthesize the three strikes of the Bay platform bell, with no source recordings."""
from array import array
from math import exp, sin, tau
from pathlib import Path
import random
import sys
import wave


RATE = 48000
# Frequency, relative amplitude and decay time. Slight splits give the metal a slow beat.
MODES = (
    (298.1, .20, .80), (597.4, .46, .62), (599.2, .22, .57),
    (726.6, .23, .43), (905.1, .13, .39), (1204.7, .31, .33),
    (1587.3, .11, .18), (2138.5, .10, .13), (2909.1, .07, .08),
    (4041.0, .038, .033),
)


def render():
    rng = random.Random(2177)
    signal = [0.] * (4 * RATE)
    for offset, gain in ((.015, .96), (.785, .87), (1.565, 1.)):
        start = round(offset * RATE)
        phases = [rng.uniform(-.14, .14) for _ in MODES]
        for n in range(len(signal) - start):
            t = n / RATE
            ring = sum(a * exp(-t / decay) * sin(tau * hz * t + phase)
                       for (hz, a, decay), phase in zip(MODES, phases))
            clapper = rng.uniform(-.24, .24) * exp(-t / .005)
            signal[start + n] += gain * (1 - exp(-t / .0012)) * (ring + clapper)
    for i in range(RATE // 4):
        signal[-1 - i] *= i / (RATE // 4)
    scale = 24576 / max(map(abs, signal))
    pcm = array('h', (round(sample * scale) for sample in signal))
    if sys.byteorder != 'little':
        pcm.byteswap()
    return pcm


if __name__ == '__main__':
    out = Path(__file__).resolve().parents[1] / 'Audio' / 'S_BayStationBell.wav'
    out.parent.mkdir(exist_ok=True)
    with wave.open(str(out), 'wb') as wav:
        wav.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        wav.writeframes(render().tobytes())

"""Recreate the included non-musical stereo test WAV from the two sweeps."""
import sys
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from host.sound import LOW, HIGH, RATE

audio = bytearray(8 * RATE * 4)
for second in range(8):
    source, pos = (LOW, 0) if second % 2 == 0 else (HIGH, 2)
    for i in range(0, len(source), 4):
        offset = (second * RATE + RATE // 4) * 4 + i + pos
        audio[offset:offset+2] = source[i:i+2]
with wave.open(str(Path(__file__).with_name("channel-check.wav")), "wb") as file:
    file.setparams((2, 2, RATE, 0, "NONE", "PCM"))
    file.writeframes(audio)

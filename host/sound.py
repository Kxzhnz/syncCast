"""SyncCast's wire format and two original, non-musical measurement signals."""
import math
import struct
import time

RATE = 48_000                     # samples per second, per channel
BLOCK_MS = 40                     # 25 sends per second
SAMPLES = RATE * BLOCK_MS // 1000
PCM_BYTES = SAMPLES * 2 * 2       # stereo, signed 16-bit PCM
HEADER = struct.Struct("<IId")    # session generation, sequence, due time (ms)
SILENCE = bytes(PCM_BYTES)


def now_ms():
    """A stopwatch on the server. A phone has a different stopwatch."""
    return time.perf_counter_ns() / 1_000_000


def pulse(low, high, count=960):
    """One quiet 20 ms sweep with soft edges, then silence to end of block."""
    samples = bytearray(PCM_BYTES)
    for i in range(count):
        fraction = i / count
        phase = math.tau * (i / RATE) * (low + 0.5 * (high - low) * fraction)
        envelope = math.sin(math.pi * fraction) ** 2
        value = round(14500 * envelope * math.sin(phase))
        struct.pack_into("<hh", samples, 4 * i, value, value)
    return bytes(samples)


LOW = pulse(800, 2700)
HIGH = pulse(3200, 6050)


def signal(seq, kind, is_reference, is_target):
    if seq % (1000 // BLOCK_MS):
        return SILENCE
    if kind == "test" or is_reference:
        return LOW
    return HIGH if is_target else SILENCE


PROFILES = {"stable": (520, 320, 115, 235), "balanced": (150, 100, 35, 75), "experimental": (80, 60, 20, 45)}


class Timing:
    """One presentation timeline for all speakers, including the host."""
    def __init__(self, start, profile="stable"):
        self.origin = start
        initial, self.floor, self.low, self.high = PROFILES[profile]
        self.lead = self.goal = float(initial)
        self.last_adjust = start
        self.last_seq = -1
        self.input_error = 0.0

    def adapt(self, now, margin, late):
        # One slow client mustn't cause only its own timeline to slip.
        if (late or margin < self.low) and now - self.last_adjust >= 1500:
            self.goal = min(1000, self.goal + 80)
            self.last_adjust = now
        elif margin < self.high:
            self.last_adjust = now
        elif now - self.last_adjust >= 20000:
            self.goal = max(self.floor, self.goal - 20)
            self.last_adjust = now

    def deadline(self, seq, arrived, live):
        # A late input packet does not redefine the whole song. Slowly follow
        # any persistent mismatch between the capture clock and host clock.
        if live:
            if self.last_seq < 0:
                self.origin = arrived - seq * BLOCK_MS
            observed = arrived - (self.origin + seq * BLOCK_MS)
            self.input_error += 0.025 * (observed - self.input_error)
            self.origin += max(-0.025, min(0.025, self.input_error * 0.02))
        self.last_seq = seq
        self.lead += max(-0.05, min(0.08, self.goal - self.lead))
        return self.origin + seq * BLOCK_MS + self.lead

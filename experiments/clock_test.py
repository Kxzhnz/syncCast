"""Optional. The lesson can wait until you have heard the app."""
import time

for _ in range(10):
    start = time.perf_counter_ns()
    time.sleep(0.01)
    print(f"{(time.perf_counter_ns() - start)/1_000_000:.4f} ms")

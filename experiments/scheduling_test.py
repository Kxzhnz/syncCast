"""Optional comparison of repeated waits and deadlines."""
import time

for mode in ("relative", "absolute"):
    start = time.perf_counter()
    errors = []
    for i in range(1, 201):
        target = start + i * 0.01
        wait = 0.01 if mode == "relative" else target - time.perf_counter()
        if wait > 0:
            time.sleep(wait)
        errors.append(1000 * (time.perf_counter() - target))
    print(f"{mode}   final error {errors[-1]:.2f} ms   worst absolute error {max(map(abs, errors)):.2f} ms")

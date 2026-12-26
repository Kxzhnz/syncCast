# Did the sounds arrive together?

A network round trip times a message. It says very little about what came out of a speaker. Use the separate **Measure** experiment to estimate an audible difference.

## Your first comparison

1. Start with the laptop and one phone. Turn off Bluetooth output. Set both individual volumes to a comfortable, audible level. Reset both delay entries to zero.
2. Use a quiet room. Keep each speaker about the same distance from the laptop microphone. With a built-in mic this can be difficult. Note the distances and keep the setup fixed.
3. When the phone reports Ready, press **Measure** on its row. The app stops the current track. Allow the laptop mic and stay quiet for about nine seconds.
4. The laptop emits a lower sweep and the phone a higher one. Other speakers receive silence. The browser compares the arrival times of those two signals in one recording. The mic recording stays in memory on the laptop.
5. Save the CSV. Repeat twice before changing anything. If the sign and size repeat, apply the suggested delay and measure again. Don't apply a correction based on a noisy run.

## Read the sign

If the median is +18 ms, the phone reached the mic 18 ms later. A phone delay of −18 ms from an initial setting of zero will schedule it earlier. The app subtracts the observed median from the current phone setting. Negative measurements work in the other direction. The adjustment range is ±200 ms.

The absolute p95 is the 95th percentile of the absolute offsets, using nearest rank. With only nine pairs it is the worst matched difference. Check the matched count. The analyser rejects runs with fewer than five usable pairs and withholds adjustment if fewer than six pairs survive, the range is at least 12 ms or correction exceeds the allowed range. A missed pulse is not counted as a perfect match. If your actual difference may exceed 245 ms, this short test is unsuitable.

## Later, validate the engineering target

- Keep a table of the device names, audio routes, versions, Wi-Fi setup, distances, volume, manual delays and results. Don't publish room codes or private host links.
- Compare before and after calibration. Repeat with the laptop and several phones, then play continuously for 30 minutes. Check dropouts and late blocks throughout. Repeat the acoustic measurement afterwards. Measurement mode begins a fresh stream, so two short tests cannot establish continuous 30-minute accuracy.
- To establish long-run performance, make an independent continuous recording with time markers, count unmatched events, and report paired p50, p95, maximum, and dropouts for each pair. For more than two devices, also measure earliest-to-latest arrival per event. A pair of phones can differ by more than either phone's offset from the laptop.
- At roughly 343 m/s, one metre of unequal path length contributes around 2.9 ms. Placement, reflections, microphone processing and output routes affect the result. A single microphone captures arrival at its position. It cannot isolate the exact time at the physical speaker cone.

The engineering goal remains under 10 ms, with under 5 ms as a stretch. No real-device accuracy is claimed.

# Engineering notes

## One click from beginning to end

The Python process creates a 20 ms swept test pulse. It chooses an absolute server time for the first block, initially about 520 ms in the future. A receiver subtracts its estimated server clock offset, applies its delay setting, then uses its audio clock to schedule the sound. The other 24 blocks of the second are silent. The laptop takes the same route.

A local file or live input replaces the synthetic source. A host-only AudioWorklet collects 1,920 samples per channel at 48 kHz. It posts the bytes back to the host page, which streams them over its loopback WebSocket. The server schedules and fans them out. Neither a whole MP3 nor a microphone recording needs to be stored on the server.

## Boundaries between modules

| File | Main entry points | Unit |
| --- | --- | --- |
| host/sound.py | now_ms, Timing.deadline, Timing.adapt | milliseconds |
| host/room.py | Room.connection, Room.control, Room.feed, Room.run | JSON controls and raw bytes |
| host/network.py | lan_addresses, qr_path, advertise, discover | IPv4 and local room discovery |
| host/httpd.py | assets | allowlisted HTTP assets, Host and Origin rules |
| receiver/engine.js | Clock.observe, schedule, Player.block | milliseconds until conversion to Web Audio seconds |
| receiver/measure.js | analyse | signed arrival differences in ms |

## Local protocol, version 1

One TCP port starts at 8765. If occupied on loopback, the launcher tries up to 14 higher ports. Host controls are restricted to the loopback listener. The private network listener exposes only the receiver and its dependencies. An optional presence announcement uses UDP multicast group 239.255.54.37 on port 45837 with TTL 1. It contains a service identifier, port and TLS flag. Never trust the sender merely because it sent a beacon.

The WebSocket endpoint is /socket. The first message is JSON with the fields t=join, role, token and name. A successful join yields welcome, state and, for the host, a roster. An invitation goes in the URL fragment, is removed from the address bar and is submitted in the first socket message. A PIN can also be entered on the speaker. Reconnect tokens live in tab session storage. A new room invalidates them.

For a ping the client records a, the server records receive time b and reply time c, and the client records d on return. Offset ≈ ((b−a)+(c−d))/2. Round trip ≈ (d−a)−(c−b). The receiver takes the median of the fastest third in an 18-sample rolling window, smoothing updates. Unequal path delays bias this estimate. The work does not adjust the OS clock.

## Audio blocks

Each receiver message is 7,696 bytes, little endian.

| Byte offset | Type | Meaning |
| --- | --- | --- |
| 0 | uint32 | Stream generation. It changes when a source changes. |
| 4 | uint32 | Sequence number |
| 8 | float64 | Target time, server monotonic ms |
| 16 | 1,920 signed int16 pairs | Left and right PCM |

The host capture message begins with a uint32 sequence and then one stereo block, or three consecutive stereo blocks when six discrete channels reach the worklet. The host selects a pair per receiver. The receiver chooses stereo, mono or one channel to duplicate to both outputs. At 25 messages per second a stereo receiver uses about 1.54 Mbit/s of payload. A room cap of 12 endpoints is a guard, not a capacity benchmark.

## Timing limits and recovery

- The receiver estimates the output mapping with getOutputTimestamp when available and plausible. It falls back to currentTime with reported base and output latency. These are estimates. Hardware, drivers and browser policies vary.
- A scheduled buffer stays adjacent to the previous one. A bounded proportional adjustment changes duration by up to 0.4% per block. This is basic variable-rate correction and may introduce pitch variation. A large clock jump flushes stale queued audio. Source arrival error is smoothed separately by Python.
- The presentation timeline is the jitter buffer. Queued Web Audio buffers store upcoming sound. Reports of little remaining time or late blocks raise a shared lead target up to 1,000 ms. A stable period reduces it towards 320 ms. Actual deadlines approach the target gradually to avoid abrupt shifts. No receiver secretly changes only its own buffer.
- TCP retransmits lost packets in order, which can delay later packets. The receiver skips expired or duplicate blocks and lets sequence gaps remain silent. A slow socket has a bounded queue. This is simple loss handling. No forward error correction or codec-based concealment is provided.
- A short Wi-Fi interruption triggers increasing retry intervals. A paired receiver may return for up to three minutes after disconnect. On a host disconnect the room stops playback for safety. A new laptop session needs fresh pairing.
- The app streams at 25 blocks per second and slows timing queries after startup. CPU, thermal behaviour and battery consumption remain unbenchmarked.

## Scope for a later product

This project is an inspectable browser prototype. It has no native drivers, native iOS background service, opaque desktop loopback interception, persistent key management, installer or packaged commercial SDK. Microphone and display capture require the user's explicit browser permission. Screen sharing may omit sound or leave the original app audible. Never capture protected content. Before distribution, review lifecycle behaviour, secure onboarding, dependency licences, accessibility, error handling, sustained timing and device-specific power use. Preserve the notices in vendor/.

## Further reading, optional

- [W3C Web Audio timing](https://www.w3.org/TR/webaudio/#dom-audiocontext-getoutputtimestamp)
- [Browser media sharing](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getDisplayMedia)
- [Microphone permissions](https://developer.mozilla.org/en-US/docs/Web/API/MediaDevices/getUserMedia)
- [WebSocket security guidance](https://cheatsheetseries.owasp.org/cheatsheets/WebSocket_Security_Cheat_Sheet.html)
- [Python websockets server API](https://websockets.readthedocs.io/en/stable/reference/asyncio/server.html)

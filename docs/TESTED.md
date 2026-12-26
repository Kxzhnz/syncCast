# Verification record for this build

## Ran in the build environment

- Python 3.12, using the bundled dependencies with external site packages disabled. Run `python -S -m unittest discover -s tests -v` from the extracted project root. The 15 tests cover control permissions, message origin, local HTTP asset isolation, PIN limits, clock math, buffer adaptation, reconnect, lock and removal, PCM pass-through, channel routing, isolated measurement signals and a host with two simulated receivers over real loopback WebSocket connections.
- JavaScript under Node 24. Run `node --test tests/engine.test.mjs` if Node is already installed. Nine tests cover outlier rejection, a simulated 30 minutes of 100 ppm clock drift, scheduling, missing and late blocks, worklet packing and microphone analysis. Synthetic arrivals at −15.5, 0, +7.625 and +61 ms were recovered within 0.125 ms in these generated signals. A missing signal was rejected.
- Extra release checks included decoding 14 random invitations with a separate QR reader, a local WSS join with a temporary test certificate and trust validation, and starting the Python launcher in local mode to retrieve its web assets and receive a matching pulse on two sockets. Temporary certificates and session credentials are excluded.
- The stereo WAV contains alternating left and right synthetic sweeps. Recreate it with `python experiments/make_check.py`.

## Still needs hardware testing

The test machine ran Linux. It could not reach the local test server from its separate cloud browser. The Windows launcher, visual layout, real browser audio permissions, microphone capture, system audio, iPhone Safari, Android Chrome, local multicast across Wi-Fi, connection recovery after sleep, native speaker delays, CPU and battery use have not been validated on physical devices. No live sound measurement or under-10-ms performance result is implied by these tests. See the short listening test in the in-app guide before relying on any readings.

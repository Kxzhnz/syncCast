# SyncCast

**Turn your everyday devices into a connected wireless speaker system.**

SyncCast is an experimental software-defined audio network that enables multiple devices connected to the same local Wi-Fi network to reproduce audio from a single host.

No additional hardware. No mandatory cloud services. No internet connection required for local audio streaming.

![Version](https://img.shields.io/badge/version-0.2.0-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)
![Python](https://img.shields.io/badge/Python-3.x-blue)
![Platform](https://img.shields.io/badge/host-Windows-lightgrey)

## Features

- Multi-device wireless audio streaming
- QR code and session code pairing
- Windows host with browser-based receivers
- Distributed clock synchronisation
- Continuous clock drift correction
- Adaptive jitter buffering
- Individual and master volume controls
- Stereo channel assignment
- Experimental surround sound
- Acoustic calibration
- Browser tab audio capture
- Automatic reconnection
- Offline local network operation

## Latency Modes

| Mode | Initial Buffer | Purpose |
|---|---:|---|
| Stable | 520 ms | Reliable playback |
| Balanced | 150 ms | Everyday listening |
| Experimental | 80 ms | Low-latency experimentation |

Buffer values are initial targets, not measured end-to-end latency.

## Getting Started

### Requirements

- Windows computer
- Python 3
- Chrome or Microsoft Edge
- iOS or Android receiver devices
- Shared local Wi-Fi network

### Installation

Clone the repository:

```bash
git clone https://github.com/Kxzhnz/syncCast.git
cd syncCast
```

On Windows, double-click `START.cmd`.

Alternatively:

```bash
python start.py
```

Required Python dependencies are bundled with the project.

### Connecting Speakers

1. Launch SyncCast on the host computer.
2. Connect receiver devices to the same Wi-Fi network.
3. Scan the QR code displayed on the dashboard.
4. Open the receiver page in a supported browser.
5. Enable audio playback.
6. Select an audio source on the host.

## Supported Audio Sources

- Local audio files
- Generated test signals
- Browser tab audio, including YouTube where permitted
- Microphone input in supported secure contexts

Native Windows system audio capture is planned.

## Architecture

```mermaid
flowchart TD
    A[Audio Source] --> B[Host Audio Processing]
    B --> C[Session and Clock Engine]
    C --> D[Local Wi-Fi Transport]
    D --> E[Windows Receiver]
    D --> F[iOS Receiver]
    D --> G[Android Receiver]
    E --> H[Scheduled Playback]
    F --> I[Scheduled Playback]
    G --> J[Scheduled Playback]
```

## Technology Stack

- Python
- JavaScript
- HTML and CSS
- Web Audio API
- WebSockets
- PCM audio streaming
- QR-based pairing

## Project Structure

```text
syncCast/
├── host/          # Host server and audio processing
├── receiver/      # Browser receiver and dashboard
├── experiments/   # Engineering experiments
├── measurements/ # Experimental measurements
├── tests/         # Automated tests
├── docs/          # Technical documentation
├── vendor/        # Bundled dependencies
├── start.py
├── START.cmd
└── README.md
```

## Engineering Goals

- Inter-device playback difference below 10 ms
- Experimental stretch target below 5 ms
- Reliable continuous playback
- Automatic acoustic calibration
- Low CPU and battery consumption
- Cross-platform native audio engines

These are research and development targets, not verified performance guarantees.

## Roadmap

- [x] Local network audio streaming
- [x] Browser-based receivers
- [x] QR code pairing
- [x] Adaptive latency modes
- [x] Individual speaker controls
- [ ] Improved automatic calibration
- [ ] Verified sub-10 ms synchronisation
- [ ] Native Windows system audio capture
- [ ] Encrypted communication
- [ ] Native Android application
- [ ] Native iOS application
- [ ] Commercial SDK

## Known Limitations

- Playback synchronisation varies between devices.
- Browser audio pipelines introduce additional latency.
- YouTube source audio may play ahead of connected receivers.
- Background playback depends on browser and operating system restrictions.
- Firewall configuration may be required.
- Guest Wi-Fi networks may prevent device communication.

## Security

SyncCast is currently an experimental prototype intended for trusted private networks.

Local communication is not encrypted by default. Do not expose the server directly to the internet or use it to transmit sensitive audio.

## Contributing

Bug reports, compatibility feedback and performance measurements are welcome through GitHub Issues.

When reporting playback issues, include your device model, operating system, browser, latency mode and observed behaviour.

## License

SyncCast is licensed under the GNU Affero General
Public License v3.0 (AGPL-3.0).

See [LICENSE](LICENSE) for details.

Third-party components retain their respective
licenses, available in the vendor/ directory.

## Developer

Developed by Kishan K S.

GitHub: [Kxzhnz](https://github.com/Kxzhnz)

---

Built to explore distributed systems, real-time networking, digital audio processing and cross-device synchronisation.
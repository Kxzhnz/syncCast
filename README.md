## Latest Development Preview

SyncCast v0.5 introduces a native Windows
desktop application, host-controlled access,
QR pairing and experimental encrypted transport.

[Explore SyncCast v0.5](https://github.com/Kxzhnz/syncCast/tree/development/v0.5)

The main branch currently contains v0.2.

# SyncCast

**Turn the devices you already own into a wireless speaker network.**

SyncCast streams audio from a Windows computer to multiple phones over a shared Wi-Fi network. It was created for gatherings where friends want to play the same audio through their own devices without buying additional speakers.

[![Version](https://img.shields.io/badge/version-0.5%20preview-blue)](https://github.com/Kxzhnz/syncCast/tree/development/v0.5)
![License](https://img.shields.io/badge/license-GPL%20v3-blue)
![Platform](https://img.shields.io/badge/host-Windows%20x64-informational)
![Status](https://img.shields.io/badge/status-experimental-orange)

## Current version

**v0.5 — Encrypted Transport Preview**

The native Windows host and browser-based receivers have been tested by the project maintainer with an iPhone and an Android phone. Initial listening tests found no noticeable delay in Fast mode. Physical speaker timing, sustained performance and larger rooms still need controlled measurement.

This branch contains source code for the desktop preview. A public downloadable Windows release has not been prepared yet.

## What you can do

- Broadcast local audio files or permitted Windows system audio to several devices.
- Join from an iOS or Android browser by scanning a QR code.
- Approve, deny, remove and lock receivers from the native desktop host.
- Change master volume, individual receiver volume, stereo channel and receiver delay.
- Synchronise audio against a shared playback clock with continuous drift correction.
- Operate on a trusted local Wi-Fi network without cloud services or mandatory internet access.
- Encrypt application audio and control records with per-connection AES-256-GCM keys, authenticated key exchange and replay checks.

## Latency settings

| Mode | Target buffer | Recommended use |
|---|---:|---|
| Safe | 240 ms | Unstable network |
| Party | 100 ms | Everyday playback |
| Fast | 60 ms | Stable network and responsive devices |

These figures are configured playback-buffer targets. They do not measure end-to-end latency or the difference between physical speakers. The engineering goal is less than 10 ms measured inter-device playback difference, with further optimisation towards 5 ms if practical.

## Getting started

### For testers

Requirements:

- Windows 10 or 11, x64, with a working audio output and Media Foundation.
- iOS or Android devices with modern browsers.
- A trusted local Wi-Fi network that allows devices to communicate.

If you have received the portable preview package from the maintainer:

1. Extract the entire package and open `SyncCast.exe`.
2. Click **Start party**. Allow private network access if Windows requests it.
3. Scan the QR code on your phone and tap **Join & enable sound**.
4. Match the request number on both devices and approve the connection from the desktop.
5. Try **Test clicks** at low volume. Choose **Play file** or **PC audio** to stream permitted audio.
6. Keep receiver pages visible with the screen awake. Start with Party mode and try Fast if playback is stable.

The portable executable does not require Python, Node.js or a browser on the host. It is unsigned. Keep Windows security protections enabled.

### For developers

Clone the preview branch:

```bash
git clone --branch development/v0.5 https://github.com/Kxzhnz/syncCast.git
cd syncCast/desktop
```

The current build script targets x86-64 Linux with Python 3, GCC and GNU binutils supporting the i386pep linker. WSL with these tools is an option on Windows.

```bash
python3 build.py
```

The native Windows executable is generated in `desktop/build/SyncCast.exe`. See the [desktop development guide](desktop/README.md) for verification commands and implementation details.

The root `START.cmd` and Python source preserve the earlier v0.2 browser-host prototype.

## Architecture

```mermaid
flowchart TD
    A["Local file or Windows audio output"] --> B["Native Windows host"]
    B --> C["10 ms timestamped stereo PCM"]
    C --> D["Per-connection authenticated encryption"]
    D --> E["Phone browser receivers"]
    E --> F["Clock correction and scheduled playback"]
```

The host captures or decodes audio, attaches a target playback time to each block, then encrypts it for each receiver. Receivers continuously estimate clock differences and schedule audio against their local audio clocks.

For system audio capture, Windows may already be playing the audio before SyncCast distributes it. A local file gives SyncCast more control over laptop playback timing.

## Security status

**Private trusted Wi-Fi only.** The v0.5 transport encrypts application audio and control messages. The receiver webpage itself is still delivered over HTTP, so an active network attacker could modify the page or steal the invitation. The experimental protocol does not replace authenticated HTTPS, and it has not undergone an independent security audit.

- Use the QR invitation or its full 32-character key. Six-digit pairing was removed in v0.5.
- Verify requests, approve only known devices and lock the room after pairing.
- Avoid public Wi-Fi, sensitive audio, and forwarding TCP port 8766 to the internet.
- Never commit credentials, invitation keys, private certificates or private recordings.

See the [security design and benchmarks](desktop/SECURITY.md) for details and limitations.

## Network Requirements

SyncCast currently operates over a local area network (LAN).

- Internet access is not required.
- The host and receivers must be on the same
  reachable local network.
- Both Wi-Fi and Ethernet connections are supported
  where network configuration permits.
- Networks with client isolation may prevent
  devices from connecting.

Devices connected to separate, isolated networks
cannot currently establish a SyncCast session.

## Current Development Status — v0.5

- Real-time Windows system audio capture
- Browser-based audio receivers
- Android, iOS and desktop browser compatibility
- QR-based session pairing
- Host-controlled device approval
- Device removal and session locking
- AES-256-GCM encrypted audio transport
- Offline operation over a local network

SyncCast has been tested by independent users.
Precise inter-device synchronisation measurements
are still pending.

## Future Development

We are exploring ways to remove the dependency
on an existing shared local network.

Planned research includes:

- Automatic nearby device discovery
- Direct device-to-device connectivity
- Router-independent communication
- Cross-network connectivity
- Adaptive connection selection
- Improved cross-platform compatibility
- Per-device latency calibration
- Secure HTTPS/WSS connections

These features are under consideration and are
not available in the current release.

## Security Notice

The current encrypted preview is intended for
trusted local networks. Audio transport is
encrypted, but the receiver webpage is served
over HTTP.

## Project Philosophy

SyncCast aims to turn everyday devices into
a synchronised wireless audio system without
requiring proprietary speakers, mandatory
cloud services or an internet connection
for local playback.

## Development roadmap

- [x] Multi-device audio streaming
- [x] Native Windows host
- [x] Host approval and session revocation
- [x] Experimental encrypted application transport
- [ ] Authenticated HTTPS/WSS receiver delivery
- [ ] Measured speaker synchronisation and long-duration testing
- [ ] Adaptive buffering and automatic acoustic calibration for the desktop host
- [ ] Native mobile receivers and background playback
- [ ] Signed Windows distribution and public release

## Contributing

Feedback and reproducible bug reports are welcome. Open a [GitHub issue](https://github.com/Kxzhnz/syncCast/issues) with the version, device models, browsers, selected buffer mode, and steps to reproduce the problem. For security-sensitive reports, avoid posting private invitations or working exploit details publicly.

## License

SyncCast's original project code is licensed under the **GNU General Public License, version 3 (GPL v3)**. See the unmodified [LICENSE](LICENSE) for the full terms.

The license permits use, study, modification and redistribution, including commercial use, subject to its conditions. Third-party components retain their own licenses and copyright notices.

- [Legacy dependencies](vendor/NOTICE.txt)
- [node-forge license](desktop/third_party/node-forge/LICENSE)
- [ws license](desktop/third_party/ws/LICENSE)

## Copyright and License

Copyright © 2026 Kishan K S.

Licensed under the GNU General Public License v3.0.

See [LICENSE](LICENSE) for details.

## Author

Developed and maintained by **Kishan K S**.

GitHub: [Kxzhnz](https://github.com/Kxzhnz)

Built to learn and apply real-time audio engineering, distributed clock synchronisation, networking and security through practical software.

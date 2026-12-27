# SyncCast Desktop 0.5 Encrypted | Windows x64 preview

Start with the executable in the portable package. No installation or Python needed to use it. Everything under this desktop directory builds the new host. The parent directory preserves the user's SyncCast v0.2 snapshot, including vendor notices and the original web host. Its startup scripts and documentation refer to the older version.

## Security preview
See ../../SECURITY.md in the portable package, or SECURITY.md in this directory, for protocol details, benchmark and threat model. Run the admission tests in READ-ME-FIRST.txt. Use only private trusted Wi-Fi.

## Read the code in this order

1. In main.c, follow the Start party click to beginRoom in lan.h. Windows supplies randomness for each invitation. The app listens on one selected LAN IPv4 address. qr.h draws the link with an invitation token in the fragment.
2. In server.h, upgrade serves the seven embedded phone assets and checks the WebSocket origin. handshake checks possession of the QR secret, authenticates an ephemeral RSA exchange, then auth requires approval over AES-GCM. Lock blocks new joins including reconnects. The room uses plain HTTP and WebSocket. Only use it on a private network you trust. Do not expose port 8766 to the internet.
3. In audio.h, localAudio queues the laptop output and publishes the same samples to a ring in shared.h. Each 10 ms stereo block has a stream number, sequence number, target playback time on the host clock and sample rate. At 48 kHz that's 480 frames or 1920 bytes of audio per block, about 1.54 Mbit/s per phone before overhead. Sender threads skip stale data. The 64-block ring is history, separate from the target lead time.
4. In phone/engine.js, Clock estimates the clock difference from quick round trips. Player maps a target to the phone audio clock, uses the output timestamp if available and nudges block duration to correct drift. The phone's Delay setting compensates for remaining speaker differences. Late blocks can leave gaps. Buffers are manually selected. The protocol uses TCP so a lost packet can delay later audio.
5. In audio.h, loopback reads the default Windows output. Its original playback has already been scheduled outside SyncCast. It cannot be held back like a local file. The app only sends the first two channels. CPU load, real speaker delay, Wi-Fi capacity and battery use still need measurement.

## Rebuild from this directory

On x86-64 Linux use Python 3, GCC and GNU binutils with the i386pep linker target. No network downloads occur in the build. The script embeds the phone files and makes import libraries using temporary export stubs. Only build/SyncCast.exe is distributed as a binary. Windows supplies the DLLs. No development tools are used by the executable.

```sh
python3 build.py
```

## Development checks

The following checks use Node, libzbar.so.0, OpenSSL development headers and the parent's bundled websockets library. The protocol harness replaces Windows sockets and clock calls with Linux equivalents. It does not test the Windows loader, desktop window, Windows audio APIs, Safari or physical speakers.

```sh
gcc tests/qrtest.c -o build/qrtest
python3 tests/qr.py
gcc -O2 tests/loopback.c -lcrypto -pthread -o build/loopback
gcc -O2 tests/bench.c -lcrypto -o build/bench
./build/bench
node tests/encrypted.mjs
node --check phone/app.js
node --test tests/phone.test.mjs
```

## Before publishing

Run on Windows and check the QR with real phones, repeated start and stop, changing networks, delayed packets and a sustained track. Measure speaker skew separately from playback latency. Review the inherited licensing discrepancy before publishing. The source snapshot's LICENSE contains GPL v3 while its README names AGPL v3. Both original files are included unchanged.

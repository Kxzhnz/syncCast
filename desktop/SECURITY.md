# SyncCast 0.5 Encrypted Transport Preview

## Scope and threat model

This is a private experimental build. Preserve 0.4 separately. The native
Windows desktop and existing low-latency PCM timing engine are unchanged
apart from transport and pairing. There is no cloud, certificate installation,
internet requirement, or fallback to unencrypted audio. The phone page is
still delivered over HTTP and loaded in the same browser.

The encrypted record protocol protects application messages from passive
packet observers without the invitation, assuming the actual receiver code
was delivered intact and the endpoints are trustworthy. It checks integrity,
rejects duplicated/reordered records, and demonstrates possession of the
room secret. It does NOT authenticate the HTTP page: an active network attacker
could replace JavaScript, read its invitation, impersonate endpoints, or
bypass cryptography. Someone with the invitation can impersonate a room.
The protocol is not TLS, is not independently audited, and gives no
individual long-term identity. Traffic size/timing, IPs, and the website
are visible. Invite holders may trigger expensive handshakes or denial of
service. An approved speaker can save decoded audio. Removing a speaker
cannot retract already-received audio. Browser memory cannot promise secure
zeroization; the Windows backend destroys key handles and wipes key buffers.

For public deployment use established TLS with a trusted certificate or a
native installed receiver that can verify host identity out of band. The
browser Web Crypto SubtleCrypto API requires a secure context. This version
uses the locally available node-forge 1.4.5 library for browser primitives and
Windows CNG for host primitives, never a custom block cipher. The library's
source, license and prebuilt browser bundle are included; ws 8.23.4 is
included for tests only. Their upstream provenance and security advisories
should be independently verified before public distribution.

## Handshake (all raw messages are binary WebSocket frames)

The QR fragment and displayed manual key are the same random 128-bit
invitation written as 32 lowercase hex characters. This ASCII string is PSK.
It is never sent to the host in plaintext. Six-digit codes are removed to
avoid offline guessing from captured proofs. Every new connection independently
uses secure random bytes for two 16-byte nonces S and C.

1. Server sends S. Client sends C followed by HMAC-SHA256(PSK,
   ASCII "SC5-client" || S || C).
2. Verify client proof and rate limit failures before generating an ephemeral
   RSA-2048 keypair with exponent 65537. Send 256-byte big-endian modulus N
   followed by HMAC-SHA256(PSK, "SC5-server" || S || C || N).
3. Client verifies proof and encrypts 32 fresh random bytes P using
   RSA-OAEP with SHA-256 and MGF1-SHA256, empty label. Send 256-byte RSA
   ciphertext X followed by HMAC-SHA256(PSK, "SC5-box" || S || C || X).
4. Server verifies the last proof and opens X. Both derive
   master = HMAC-SHA256(PSK, "SC5-key" || S || C || P),
   server-to-client = HMAC-SHA256(master, "SC5-s2c"),
   client-to-server = HMAC-SHA256(master, "SC5-c2s").
   All labels are ASCII, and all other fields binary except PSK.
   Ephemeral RSA private key destroyed immediately after handshake. Later
   disclosure of invitation alone does not reveal recorded premaster values
   assuming endpoint keys were erased and RSA remains secure. This is
   a custom PSK-authenticated key transport, not a formally verified PFS claim.
5. Client sends authenticated encrypted JOIN plus name. Server sends encrypted
   WAIT with request number. Host approves; only then OK, STATE, audio and
   clock replies. Lock rejects pending/new requests; Remove closes the socket,
   destroys its keys, and reconnect requires a new handshake and approval.
   End party rotates invitation on the next Start party.

## Records

Header is 1 byte application type (1 text, 2 audio) then a little-endian
32-bit sequence number. AES-256-GCM nonce is the sequence bytes followed
by 8 zero bytes. The full 5-byte header is authenticated as AAD. Output
contains header, ciphertext of same length as plaintext, and 16-byte tag.
Each direction has its own independent 32-byte key, separate counter from
zero, and expires after 4,194,304 records (roughly 11 hours at 100/s).
Sequence mismatch, invalid tag, oversize records, malformed handshake, or
plaintext application frame terminate the connection. Standard WebSocket
transport control frames are outside this application encryption. TCP
ordering is assumed; missing or rejected records require new handshake.
The prior audio epoch/sequence/timestamp and drift correction are unchanged.

## Performance

Test environment: Linux x64 AMD EPYC 7763, Node 24.24.0, OpenSSL as a test
substitute for CNG. Typical stereo 48 kHz 10 ms frame: 1920 PCM bytes + 20
existing header bytes. Encryption adds 21 bytes per frame (1.08% over
1940 bytes, or 2.1 kB/s per receiver before WebSocket/TCP overhead).
RSA runs at pairing, not per audio packet.
Measured microbenchmark examples (not Windows or smartphone measurements):
- OpenSSL host encryption, 10,000 samples: median 0.0013 ms, p95 0.0013 ms.
- Forge receiver decryption, 2,300 samples after warmup: median 0.7104 ms,
  p95 1.4753 ms in one run.
- Forge seal + open: median 1.5523 ms, p95 3.1205 ms in the same run.
Actual mobile CPU, GC pauses, CNG and Wi-Fi can differ. Repeat on devices.
These figures are computation time, not end-to-end or inter-speaker latency.
Safe 240 ms, Party 100 ms and Fast 60 ms buffer targets remain unchanged.

## Verification

Run from Source/desktop on Linux:
  python3 build.py
  gcc tests/qrtest.c -o build/qrtest && python3 tests/qr.py
  gcc -O2 tests/loopback.c -lcrypto -pthread -o build/loopback
  gcc -O2 tests/bench.c -lcrypto -o build/bench && ./build/bench
  node tests/encrypted.mjs
  node --test tests/phone.test.mjs

The test harness exercises C server/records using OpenSSL, the actual
vendored browser crypto and phone handshake code in Node, independent
AES-GCM output comparison, replay and tamper rejection in both directions,
invalid invitation, forged server proof, rejected modified key transport,
no audio before approval, lock, removal, fresh approval, and old-invite
rejection after room rotation. Two streams preserve identical shared
deadlines. QR invitations and previous timing tests are retained.

Windows CNG runtime, desktop GUI, real mobile browsers and speaker playback
have not been executed here. On launch the app checks a fixed AES-GCM and
HMAC output using CNG, refusing to open a room if that check fails. RSA
key exchange will still need real Windows testing. No audit, trusted TLS,
code signature, or commercial production readiness is claimed.

References:
https://developer.mozilla.org/en-US/docs/Web/API/Web_Crypto_API
https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/ns-bcrypt-bcrypt_authenticated_cipher_mode_info
https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptgeneratesymmetrickey
https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/ns-bcrypt-bcrypt_rsakey_blob

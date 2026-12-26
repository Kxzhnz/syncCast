# SyncCast Lab

One Windows laptop supplies audio to its own speakers and to phones on the same Wi-Fi. The goal is to make the sound arrive together. This is an experimental application with source code, a listening guide and repeatable software tests.

## Start with one click

1. Extract the whole ZIP somewhere new. Your original project can stay as it is.
2. Run **START.cmd**. Alternatively, open the extracted folder in VS Code and type `python start.py`. Use a recent Chrome or Edge on the laptop. Keep the terminal open.
3. Set the laptop volume low. Press **Play test** and listen. Press **Stop**.
4. Click **How it works**. The nine short lessons each explain one part you can try. The same guide opens offline from `receiver/guide.html`.

The runtime needs Python 3.10 or newer on the host. There is no pip step, Node installation, cloud account, router change or internet connection needed for normal use. The ZIP includes two Python libraries in `vendor/` with their licence notices. The optional JS tests need Node 20 or newer.

## Add a phone when you're ready

Use a private Wi-Fi network. On the phone, scan the QR or open the **Manual address** and type the six-digit room code. Tap **Join & enable sound**. On iPhone use Safari, on Android try Chrome. Leave the page visible and the screen awake. The device should appear under **Speakers**. Press **Play test** again.

For another laptop you can run **JOIN.cmd** or `python start.py --join` to listen for nearby SyncCast rooms. Check the address against the host, choose it and enter the PIN. This uses a small local multicast announcement every two seconds. Some networks block multicast. The QR and manual address do not depend on it. Browsers on phones join by QR or code. The host lists each joined speaker automatically.

**Open test speaker** creates an extra receiver tab for a one-computer experiment. Use the room code. Two tabs on one laptop do not simulate two physical clocks.

## Controls

| Control | What happens |
| --- | --- |
| Test sound | Sends one short calibration pulse per second. Try this before music. |
| Audio file | Pick an authorised local MP3, WAV or other browser-supported recording. The included `experiments/channel-check.wav` alternates left and right test pulses. Pause, resume, seek or stop from the laptop. Seeking affects future audio after the buffer. |
| Microphone | Sends live laptop mic input with permission. The laptop monitor mutes to reduce feedback. Keep phones away from the mic and begin at low volume. |
| Tab audio | Choose a different tab or supported screen and enable sharing its audio. The app requests a display stream to obtain the audio track. It sends and stores no images. Click Stop to release the capture. The availability of system sound and the original app's own local playback depend on the browser and OS. |
| Master / row slider | Adjust the whole room or one speaker. These sliders change app gain. Physical phone volume still works independently. |
| Stereo / Left / Right / Mono | Stereo preserves the pair. Left or Right plays that channel through both outputs. Mono averages the pair. |
| 5.1 input | If the browser actually delivers six discrete channels, extra routes become selectable during playback. Assign Centre, LFE or Surround L/R to individual speakers. Normal Stereo selects the front pair. Many decoders downmix before the app receives audio. There is no simulated surround or bass management. |
| Delay | Positive values play later. Negative values play earlier. A route or delay change can cause a short gap while the device queues fresh audio. |
| Measure | Compare one phone to the laptop using two different short sweeps and the laptop microphone. Review the result, optionally apply the suggested delay, then measure again. See `docs/MEASURE.md`. |
| Lock room | Block new joins. Previously paired tabs can reconnect. Removing a speaker also locks the room. Restart to invalidate every code and reconnect token. |

## Privacy and transport

**The default test room uses HTTP and WebSocket without encryption.** A private Wi-Fi network alone does not protect the stream or PIN from a person able to inspect traffic. Use non-sensitive, authorised audio on a trusted home network. Do not forward ports, publish the room, send passwords, share your private host link or turn off your firewall. Use `python start.py --local` for a laptop-only run. The microphone used by Measure stays in the host tab. Microphone broadcast is a separate opt-in mode that transmits audio.

The host controls are served only on loopback and need a fresh random secret. A phone joins with the random QR invitation or a six-digit PIN with an attempt limit. A room lock allows active and recently disconnected paired devices to return. Stop the server to end the session completely. Only the selected private IPv4 interface and loopback are bound. The app never serves arbitrary project files.

**Optional encrypted LAN mode** requires a trusted certificate and its private key in PEM format. The certificate must include the chosen Wi-Fi IPv4 address in its subject alternative names and be trusted by every receiver. Keep the private key outside the repo. Example with your own address and certificate paths follows.

```powershell
python start.py --ip 192.168.1.10 --cert "C:\SyncCastKeys\chain.pem" --key "C:\SyncCastKeys\private.pem"
```

The laptop controller remains local at 127.0.0.1. The phone address should now start with HTTPS. If a phone shows a certificate warning, stop and fix certificate trust or use laptop-only mode. Do not bypass warnings. There is no automatic trust provisioning, audit or persistent device identity in this lab build. Use `--no-discovery` to turn off the presence announcement.

## If something goes wrong

| Symptom | First thing to try |
| --- | --- |
| No browser appears | Keep the terminal open. Paste the full private host URL printed there into Edge or Chrome on the laptop. |
| Python is missing | Run `py -3 --version`. If Python 3.10+ is installed, try `py -3 start.py`. |
| Phone times out | Use the same non-guest Wi-Fi and allow Python on private networks only. Check Wi-Fi isolation and the Windows Wi-Fi IPv4 address. Follow `START_HERE.txt` to select the correct adapter. |
| Code rejected | Check the current host window, lock status and code. Six incorrect PINs cause a one-minute cooldown. A restarted host creates a new session. |
| Phone connected but silent | Keep the tab open. Touch Enable sound if prompted, check media volume, Silent mode, Bluetooth routing and both app sliders. Try the test pulse and refresh if needed. |
| Echo, stuttering or unexpected delay | Reset manual delay to 0, disable Bluetooth output for the experiment, use the built-in speakers, stop other heavy network transfers and rerun Measure. |
| Mic test cannot find both signals | Use moderate volumes, reduce room noise, check the input device and try other placements. Some laptop mic processing suppresses its own speaker. |
| Need a diagnostic | In the extracted folder run `python -m unittest discover -s tests -v`. Tests use loopback only. They do not measure physical playback. |

## Read the code in this order

1. `START.cmd` launches `start.py`. That Python file chooses an address and opens the browser.
2. `host/sound.py` creates the pulses and calculates when blocks should play.
3. `host/room.py` decides who is connected and sends blocks, volume and timing messages.
4. `receiver/app.js` joins a room, receives messages and tries to reconnect.
5. `receiver/engine.js` translates clock readings and schedules samples. The laptop uses this too.
6. `receiver/studio.js` wires the buttons. `receiver/capture.js` reads live samples. `receiver/measure.js` analyses a short mic recording.
7. `docs/ENGINE.md` covers protocol details. `docs/TESTED.md` distinguishes tested behaviour from unverified hardware results.

The earlier clock exercises are optional in `experiments/`. The app does not import them. Leave the vendor folder alone while learning.

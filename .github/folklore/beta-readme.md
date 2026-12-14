## Folklore emulator beta

This is a test build of an RPCS3 fork that tunes Sixaxis motion controls for **Folklore**. Captures should respond reliably when you yank the controller upward. It's an early build, and the motion settings are still being tuned. That's what we need your help with.

### What you need
- **Windows 10 or 11, 64-bit.**
- **Your own copy of Folklore**, dumped from your PS3: BCUS98147 (US), BCES00050 (EU) or BCJS30009 (JP). This release doesn't include the game and nobody will send it to you.
- **PS3 system firmware** (`PS3UPDAT.PUP`) from Sony's PlayStation site. The emulator asks for it the first time you start it.
- **A controller with motion sensors:**
  - **DualShock 4 or DualSense:** works over USB or Bluetooth with no extra drivers.
  - **DualShock 3:** needs the [DsHidMini](https://docs.nefarius.at/projects/DsHidMini/) driver set to **SXS** mode. If the driver is missing or set wrong, the gamepad settings window says what's wrong.

### Setup
1. Install the **Microsoft Visual C++ Redistributable (x64)**: https://aka.ms/vc14/vc_redist.x64.exe. Without it, the emulator won't start and Windows shows a "VCRUNTIME140.dll was not found" error. If a newer version is already installed, the installer says so and you can close it.
2. Download the `.7z` file below and extract it to a folder of its own. Windows 11 can open `.7z` files directly. On Windows 10, use 7-Zip.
3. Run `rpcs3.exe`, install the firmware, then add your Folklore dump.
4. Connect your controller and pick it in **Configuration → Gamepads**.
5. Start Folklore. On first boot, the Folklore motion settings for your controller are applied automatically.
6. Optional: in **Gamepads → Motion Controls**, lay the controller flat and click **Calibrate**. You can also try the **Folklore** presets or adjust sensitivity there. If you change these settings, please say so in your report.

### Antivirus warnings
Some antivirus programs raise false alarms about the emulator and about the files it creates from your game. None of these files can run on Windows by themselves.

- **`rpcs3.exe`:** some scanners flag it with a generic warning, for example ClamAV's `Win.Malware.Razy`. The official RPCS3 release, built by the RPCS3 project from the same code this fork starts from, gets the same detection. RPCS3 is a large program without a paid code-signing certificate, which pattern-based scanners often distrust. Check that your download wasn't tampered with by comparing its SHA-256 with the one listed below.
- **The `cache` folder:** the first time you start Folklore (the "Compiling PPU Modules" bar), the emulator translates the game's PS3 code into PC code and saves it as `.obj` files in `cache`, so later boots are faster. Scanners sometimes distrust newly created program code like this. If those files are deleted, the emulator just rebuilds them on the next boot.
- **The game's own files, such as its music:** Folklore keeps its music in `.SGB_` sound files. At least one of them, `BGM_200.SGB_`, happens to start with the same first bytes as a Windows shortcut file. It isn't one: it's music, and nothing on a PC can run it. A scanner that only looks at the first few bytes may still warn about it. This applies to your own copy of the game, wherever you keep it.

If your antivirus quarantines any of these files, restore them and add the emulator folder (and the folder with your game) as an exception. Only do that for an emulator downloaded from this release page and a game dumped from your own disc.

### Playing with a keyboard
Keyboards have no motion sensors, so this build has keys that send the motion a controller would. Hold a key to keep doing that motion. Hold longer if the game runs slowly.

| Motion | Key |
|---|---|
| Yank up (capture Folks) | I |
| Push forward | K |
| Shake side to side | H |
| Tilt left / right | J / L |
| Tilt forward / back | Y / N |
| Twist left / right | U / O |

To capture a Folk: hold R1 (E) to lock on, then hold I when the Folk's spirit turns red. If yanks are too weak or too strong, change `Motion Key Strength Percent` (25–300) in `config/input_configs/global/Default.yml`. The keys can be changed in that file too.

### What to test
- **Capturing Folks:** does an upward yank work every time? Does it need too much force, or too little?
- **False triggers:** does a capture ever go off when you didn't yank?
- **Anything else** that breaks, such as crashes, graphics problems or controllers not being detected.

### Reporting
Use the **[Folklore beta report form](https://github.com/{{REPO}}/issues/new?template=0-folklore-beta.yml)**, one problem per report. Please attach `RPCS3.log.gz` from the emulator folder.

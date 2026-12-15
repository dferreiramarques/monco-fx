Free, open-source circuit models of real audio hardware, for Windows 64-bit (VST3, CLAP and VST2). MIT licence.

### Download
- **`monco-fx-setup-windows-x64.exe`**: the installer. Pick the plugins and formats (VST3 and CLAP by default, VST2 optional); it can be removed from Windows' installed apps.
- **`Pedalboard.vst3`, `KappaHybrid60.vst3`, `ValveChannel.vst3`, `GreenRinger.vst3`, `KerfComp.vst3`, `KerfDrive.vst3`, `KerfBits.vst3`, `KerfReverb.vst3`**: a single plugin file you can drop straight into `C:\Program Files\Common Files\VST3\`. The `.clap` files go into `C:\Program Files\Common Files\CLAP\`.
- **Zips**: all plugins, or one per plugin, with VST3/CLAP/VST2, instructions (EN/PT), licence and third-party notices.
- `SHA256SUMS.txt`: checksums.

### Plugins
- **Pedalboard 0.1 (new)**: every monco-fx pedal on one board, as in Kerf: Kerf Comp, Drive, Bits and Reverb plus Green Ringer, Valve Channel and Kappa Hybrid 60. Drag a pedal by its name to change the order, take pedals off the board and put them back with the + after the last pedal, a footswitch per pedal and a Bypass for the board. The order is saved with your session. Own UI.
- **Kerf Comp, Drive, Bits and Reverb 0.1 (new)**: Kerf's four effects, each as its own plugin, with every control on the pedal and the footswitch as bypass. Comp pulls the level towards a target (running RMS); Drive is soft or hard clipping with tone; Bits reduces bit depth and sample rate; Reverb is room or hall echoes with a 2 s diffuse tail. They start audible (Mix up), unlike on the board.
- **Kappa Hybrid 60 0.1**: guitar preamp after the Vexel Kappa Hybrid 60. Hi-Z/line input, two 12AU7 stages, switchable 12AX7 overdrive, active 4-band EQ, high/low-cut filter, natural valve compression (cathode bias shift + grid blocking), and a Fane Medusa 100 12" speaker sim in a closed cab with an SM57, built from the speaker's datasheet. Own UI with a magic-eye meter.
- **Valve Channel 0.1**: valve mic preamp (DMP-1g-style EF86 / 13D9 / 5814A) with a console-style EQ. Own UI.
- **Green Ringer 0.2**: octave-up fuzz after the Dan Armstrong Green Ringer. Si/Ge diodes, Balance, Wear.

The installer and plugins aren't code-signed yet, so Windows SmartScreen may warn: choose *More info → Run anyway*.

More about the suite: https://dferreiramarques.github.io/monco-fx/

---

**PT** — Instalador para Windows (escolhe plugins e formatos), ficheiros VST3 para arrastar diretamente para a pasta de plugins, e zips. Pedalboard (novo: todos os pedais numa pedalboard, como no Kerf), Kerf Comp, Drive, Bits e Reverb (novos, cada um como plugin), Kappa Hybrid 60, Valve Channel e Green Ringer. Licença MIT.

# Spectra

A small metering plugin (VST3) that sits as a bar at the end of your master.
Audio passes through untouched — it only measures.

**Meters**
- **Waveform** — scrolls right to left. Colour shows where the energy is: violet = lows, blue = mids, gold = highs. Gold ticks at the top and bottom mark clipped moments. Click **4 S** to switch between 2, 4, 8 and 16 seconds.
- **Spectrum** — smooth line plus a slower peak-hold line. Hover to read frequency, note (with cents) and level. Double-click to clear the peak hold. **LOW** (top right) shows the strongest note between 25 and 250 Hz — handy for tuning kicks and bass; read it during the kick tail.
- **Stereo** — stereo field (auto-zooms so quiet material stays visible) and a correlation bar. Gold / below 0 means phase problems.
- **Loudness** — short-term and integrated LUFS (EBU R128), momentary (M), true peak max (TP, 4x oversampled) and a clip counter (true peak above 0 dBTP).
- **RESET** clears integrated, TP max and clips. **FREEZE** holds every meter so you can study a moment.

The display has a 4.5 dB/octave tilt (like most analyzers), so a balanced mix looks roughly flat. Hover readouts show the real level.

## Build
Push this repo to GitHub. The **Build macOS** and **Build Windows** actions run on every push; download the zip from the run's *Artifacts*. Both also run a loudness accuracy test first.

## Install on Mac
1. Unzip `Spectra-macOS-VST3.zip` and move `Spectra.vst3` to `~/Library/Audio/Plug-Ins/VST3`.
2. If macOS blocks it, run in Terminal: `xattr -cr ~/Library/Audio/Plug-Ins/VST3/Spectra.vst3`
3. In FL Studio: *Options → Manage plugins → Find installed plugins*, then load **Spectra** in the last slot of the master.
4. Tip: in the plugin window menu choose **Detached** so you can park the bar anywhere on screen. Drag the bottom-right corner to resize; size is remembered per project.

## Install on Windows
Unzip and copy `Spectra.vst3` to `C:\Program Files\Common Files\VST3`, then rescan in FL Studio.

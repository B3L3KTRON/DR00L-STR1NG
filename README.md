# DR00L STR1NG

![macOS Build](https://github.com/B3L3KTRON/DR00L-STR1NG/actions/workflows/macos.yml/badge.svg)

Algorithmischer 8-Voice-Sampler/Sequencer für macOS – Neubau von Twerks **drool string ukelele** (Max/MSP, 2004, PowerPC).
JUCE 8 · Standalone + AU + VST3 · Universal Binary (Apple Silicon + Intel) · macOS 11+

## Konzept

8 Sampler-Module spielen deterministische Zufallstabellen (64 Schritte) ab. Jedes Modul hat eine eigene Looplänge (1–64) und eigene Rate → die Loops driften polymetrisch gegeneinander, bleiben aber sample-genau am globalen Tempo.

| Regler | Wirkung |
|---|---|
| **Seed** | erzeugt alle 8 Tabellen neu. Gleicher Seed = exakt gleiches Pattern (speicherbar, teilbar) |
| **Density** | Trigger-Wahrscheinlichkeit pro Step (global × pro Modul) |
| **Range** | Streuung von Pitch (±12 st), Startpunkt, Panning, Gain, Reverse |

Density/Range skalieren die Tabelle nur – das Pattern bleibt beim Drehen stabil und morpht.

## Signalfluss

```
8 Module ─┐
2 File-Player ─┼─> MIX ─> 2 Looper (Quelle MIX oder M1–M8) ─> FFT-Filter ─> Seq-Delay ─> FX-Bus (4 Plugins) ─> Master
```

Details der Bausteine:

```
8 × Voice (Hermite-Interpolation, AD-Hüllkurve, Declick-Retrigger, Random-Pan)
   → FFT-Filter (STFT 2048 / Hop 512 · Gate | Freeze · Latenz 2048 Samples, an Host gemeldet)
   → Seq-Delay (Zeit pro 16tel aus Seed-Tabelle, Tape-Glide, LP + tanh im Feedback)
   → Master
```

- **Seq A / Seq B:** 2 × 64-Step-Sequencer. Ziel-Modul wählen → das Modul folgt dem Step-Raster statt dem Zufall (Pitch/Pan usw. bleiben aus der Tabelle). **FREEZE** übernimmt das aktuelle Zufalls-Pattern des Moduls in den Sequencer.
- **Clock:** im Plugin Host-Sync (PPQ, zustandslos → Loop/Scrub sauber), im Standalone interne Clock.
- **Samples:** WAV/AIFF/FLAC/…, max. 60 s pro Slot, Drag & Drop auf die Modulzeilen (mehrere Dateien werden verteilt). Laden lock-frei für den Audio-Thread.

## Build

### Ein-Klick: Mac-Builder

Im Finder **`Build DR00L STR1NG.command`** doppelklicken. Der Builder prüft Compiler und CMake (holt fehlendes selbst), baut AU + VST3 + App, installiert alles, validiert das AU mit `auval` und startet die App. Braucht **keine Xcode-App**, nur die Command Line Tools (`xcode-select --install`). Optionen im Terminal: `--universal` (Apple Silicon + Intel), `--clean`.

### Manuell

```bash
cmake -B build -G Xcode            # JUCE wird automatisch geholt
cmake --build build --config Release
```
Lokales JUCE: `-DJUCE_DIR=/pfad/zu/JUCE`. Tests: `-DDROOL_TESTS=ON` → `DroolRenderTest` (Offline-Render, Determinismus, Stress) `DroolSnapshot` (Editor in beiden Looks als PNG) und `DroolVideo` (Animations-Frames, z. B. für Demo-Videos).

## CI

Jeder Push auf `main` baut auf GitHub Actions (macOS 15, Intel-Runner) AU, VST3 und Standalone als Universal Binary, lässt den Render-Test laufen, prüft die Architekturen, validiert das AU mit `auval` und legt die drei Pakete als ZIP-Download an den Lauf.

## Roadmap

- [x] Phase 1: DSP-Kern, Clock, 8 Module, Seq A/B, FFT-Filter, Seq-Delay, Zwei-Look-Editor (Classic / Experimental)
- [x] DRIP-Layout + Logo A: Tropfen-Regler, Saiten mit hängenden/fallenden Tropfen, 64-Drop-Sequencer, Stalaktit-Spektrum, Ripple-Delay, tropfende Header-Kante
- [x] Animationen: Regler tropfen beim Drehen, OUT-Tropfen-Meter, Beat-Puls auf Play, Wackel-Badges, Reseed-Pop-in, wandernder Glanz; Tropfenfarbe Lime→Cyan als Leitfarbe
- [x] Zeichenbare Zufallstabellen: Lanes CHANCE, PITCH, START, PAN, LEVEL, REV direkt auf den Saiten bemalen (wird gespeichert; neuer Seed = neue Tabellen)
- [x] 2 Looper: taktgenaue Aufnahme ab der nächsten 1 (1/2/4/8 Takte), Quelle MIX oder einzelnes Modul, DUB, REV, x1/2–x2, Clear
- [x] 2 File-Player: lange Dateien (bis 10 Min.), Start/Länge/Pitch/Level, FREE oder BAR-Retrigger
- [x] FX-Bus: 4 Slots für VST3/AU-Effekte, Plugin-Scanner, Editor-Fenster, Bypass, Latenzausgleich, wird mit dem Projekt gespeichert
- [x] Master-REC: freie Aufnahme des Ausgangs als 24-Bit-WAV (lock-freier FIFO, ~/Music/DR00L STR1NG/Recordings)
- [x] Smarter Loop-Export: taktgenau ab der nächsten 1 (1–16 Takte), nahtlos (Delay-/Release-Fahne automatisch geschätzt und auf den Anfang gefaltet), Latenzausgleich (FFT + Plugins), optional Stems (M1–M8, FILES, LOOPERS; stille Spuren werden weggelassen) und Normalisierung auf −1 dBFS, ACID-Tempo + SMPL-Loop-Punkte in der WAV, Ziehen-Chip für Drag & Drop direkt in die DAW (~/Music/DR00L STR1NG/Loops)
- [x] Würfel pro Spur + global mit musikalischen Regeln (Pitch nur Oktaven/Quinten/Quarten, polymetrische Loop-Längen, log. Decay, stabile Pegel), CHAOS-Regler, Spuren sperren, UNDO (30 Schritte, Cmd+Z; Cmd+R = alles würfeln)
- [ ] Seed-Morph (zwischen zwei Seeds überblenden)
- [ ] MIDI-Learn, Presets

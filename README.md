<h1 align="center"><img src="tools/signe/start/title.png" width="168" height="205" alt="LOCAL"></h1>

<p align="center"><strong>A generative synth experience for the M-VAVE FM-1.</strong></p>

<p align="center"><a href="https://gjelly.com/LOCAL">Explore Dad’s Attic</a> · <a href="https://gjelly.com/LOCAL/play/">Play in your browser</a> · <a href="https://gjelly.com/LOCAL/install">Install on FM-1</a> · <a href="docs/LOCAL.md">User guide</a> · <a href="BUILD-REPRODUCIBILITY.txt">Build from source</a> · <a href="LICENSE">License</a></p>

Settle in to a melody by the campfire. Arpeggiate over the breaks below the city streets. Escape upstate for a chill beat.

[**LOCAL 1.0**](https://gjelly.com/LOCAL/what-is-local) turns the FM-1 into a band you can play with. Start a phrase and leave a gap. The band picks up your rhythm and plays a reply. Each locale has nine instruments, five animated views and a Small Music Model that runs right on the FM-1.

<p align="center"><img src="docs/signe/places.png" width="720" alt="Porter St, Downshore, Hudson and Undercity in the Home, Mix and FX views"></p>

## Play your first phrase

On **Porter St**, count the white keys from the left. Play **5, 8, 6** on “one, and, two” and leave a little space. When the phrase comes around again, play **12** in place of **8**. Listen for how the band answers. Tap **ARP** to undo your last change.

- Turn **PRESETS** on **HOME** to move between Bass, Keys and Lead. Turn **ALGORITHM** to choose an instrument and **SELECT** to shape its sound.
- Turn up **Drift** to let the music mutate and evolve, or tighten it up to get back to what you played.
- Press **ENV**, browse with **KNOB 1** or **SELECT**, then press **ENV** again to visit another place. **HOME** cancels.
- Stop the band to play any of the 36 instruments on its own.

The [illustrated playing guide](docs/LOCAL.md) covers playing over a loop, changing scales, mixing the band and connecting over MIDI and USB audio.

## Install on your FM-1

Save your work and make a backup. Connect the FM-1 by USB and open the [LOCAL installer](https://gjelly.com/LOCAL/install) in desktop Chrome or Edge. If it asks for JamesOS first, follow the link to install JamesOS 1.0.1, then come back to LOCAL. **Installing JamesOS from M-VAVE V16 clears all twelve project slots.**

LOCAL leaves saved JamesOS projects in place but can’t open them. To use them again, [return to JamesOS](https://gjelly.com/JamesOS/install).

## Build the firmware

The [1.0 release](https://github.com/aarongrando/LOCAL/releases/tag/v1.0) contains the FM-1 application for build **9134**. The application leaves the bootloader in place.

The source includes the Plaits engines, model weights, pixel art and sound bank. Follow the [compiler setup](docs/BUILD.md) and [build recipe](BUILD-REPRODUCIBILITY.txt) to build it with pi32v2 LLVM and the AC79 SDK. The application and updater use shared USB IDs for private use. See the [firmware notes](tools/signe/README.md) for details.

| Source | Contents |
| --- | --- |
| [`firmware/src`](firmware/src/) | Instrument, band, audio effects and display |
| [`firmware/scenes`](firmware/scenes/) | Artwork and animation for the four locales |
| [`firmware/plaits`](firmware/plaits/) | Plaits engines and FM-1 profile |
| [`tools/signe`](tools/signe/) | Artwork, ambience and Small Music Models |

## License and credits

LOCAL is an independent instrument by Aaron Grando, unaffiliated with M-VAVE or Mutable Instruments. The firmware is [GPL-3.0-only](LICENSE). [Third-party components](docs/legal/THIRD-PARTY-NOTICES.md) retain their own terms.

[JamesOS](https://github.com/aarongrando/JamesOS) is LOCAL’s direct ancestor. LOCAL uses its FM-1 hardware support and sound engines.

JamesOS builds on [Dinghy](https://github.com/zvenson/dinghy) by zvenson and [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita and Hügelton Instruments, with [SLOOP](https://github.com/isod89/sloop-fm1) contributions. The Plaits package as a whole is GPL-3.0-only. Plaits and stmlib by Emilie Gillet retain their MIT notices. [m-bootloader](https://github.com/jvitkauskas/m-bootloader) is MIT. The keyboard support in this tree derives from M. Geisler’s Felucca SMK-37 port. Chakra Petch is covered by the [SIL Open Font License](docs/legal/HD-FONT-NOTICE.md).

<h1 align="center"><img src="tools/signe/start/title.png" width="168" height="205" alt="LOCAL"></h1>

<p align="center"><strong>A generative synth experience for the M-VAVE FM-1.</strong></p>

<p align="center"><a href="https://gjelly.com/LOCAL">Explore Dad’s Attic</a> · <a href="https://gjelly.com/LOCAL/install">Install on FM-1</a> · <a href="BUILD-REPRODUCIBILITY.txt">Build from source</a> · <a href="LICENSE">License</a></p>

Settle in to a melody by the campfire. Arpeggiate over the breaks below the city streets. Escape upstate for a chill beat.

[**LOCAL 1.0**](https://gjelly.com/LOCAL/what-is-local) turns the FM-1 into a band you can play with. Start a phrase and leave a gap. The band picks up your rhythm and plays a reply. Each locale has nine instruments, five animated views and a Small Music Model that runs right on the FM-1.

<p align="center"><img src="docs/signe/places.png" width="720" alt="Porter St, Downshore, Hudson and Undercity in the Home, Mix and FX views"></p>

## Play your first phrase

On **Porter St**, count the white keys from the left. Play **5, 8, 6** on “one, and, two” and leave a little space. When the phrase comes around again, play **12** in place of **8**. Listen for how the band answers. Tap **ARP** to undo your last change.

- Turn **PRESETS** on **HOME** to move between Bass, Keys and Lead. Turn **ALGORITHM** to choose an instrument and **SELECT** to shape its sound.
- Turn up **Drift** to let the music mutate and evolve, or tighten it up to get back to what you played.
- Press **ENV**, browse with **KNOB 1** or **SELECT**, then press **ENV** again to visit another place. **HOME** cancels.
- Stop the band to play any of the 36 instruments on its own.

## Install on your FM-1

Connect your FM-1 by USB. Open the [LOCAL installer](https://gjelly.com/LOCAL/install) in Chrome or Edge on a computer and follow the steps there.

## If you see Not Saved or CAN’T VERIFY

**Not Saved** means LOCAL couldn’t confirm that it saved your latest changes. Keep the FM-1 on. If you want to keep what’s playing, record the audio before you switch off.

**CAN’T VERIFY** means LOCAL couldn’t check its sounds, your saved songs or the FM-1’s storage, so it didn’t start. Don’t clear the storage or install other firmware yet. Take a picture of the whole screen and [get help](https://github.com/aarongrando/LOCAL/issues).

## Build the firmware

The [1.0 release](https://github.com/aarongrando/LOCAL/releases/tag/v1.0-build-9279) contains the FM-1 application for build **9279**. The application leaves the bootloader in place.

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

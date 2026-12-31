<h1 align="center"><img src="tools/signe/start/title.png" width="168" height="205" alt="LOCAL"></h1>

<p align="center"><strong>A generative synth experience for the M-VAVE FM-1.</strong></p>

<p align="center"><a href="https://gjelly.com/LOCAL">Explore Dad’s Attic</a> · <a href="https://gjelly.com/LOCAL/install">Install on FM-1</a> · <a href="BUILD-REPRODUCIBILITY.txt">Build from source</a> · <a href="LICENSE">License</a></p>

[**LOCAL 1.01**](https://github.com/aarongrando/LOCAL/releases/tag/v1.01-build-9408) turns the FM-1 into a band you can play with. Start a phrase and leave a gap. The band picks up your rhythm and plays a reply. Each place has nine instruments, five animated views and its own Small Music Model on the FM-1.

<p align="center"><img src="docs/signe/places.png" width="720" alt="Porter St, Downshore, Hudson and Undercity in the Home, Mix and FX views"></p>

## Play your first phrase

On **Porter St**, count the white keys from the left. Play **5, 8, 6** on “one, and, two” and leave a little space. When the phrase comes around again, play **12** in place of **8**. Listen for how the band answers. Tap **ARP** to undo your last change.

- Turn **PRESETS** on **HOME** to move between Bass, Keys and Lead. Turn **ALGORITHM** to choose an instrument and **SELECT** to shape its sound.
- Turn up **Drift** to let the music mutate and evolve, or tighten it up to get back to what you played.
- Press **ENV**, browse with **KNOB 1** or **SELECT**, then press **ENV** again to visit another place. **HOME** cancels.
- Stop the band to play any of the 36 instruments on its own.
- To start a new phrase with the same sounds, stop the band and hold **EDIT** for two seconds. **Reset Notes** clears this place’s notes, including locked parts and the recorded loop. Your key, scale, instruments and effects stay in place.

[Listen to all four places](https://gjelly.com/LOCAL/what-is-local)

## Play and record

Try the low notes on Bronze in Hudson. Then switch to Downshore and listen to Kalimba ring above the surf. Turn **AMBIANCE** on FX to bring the surroundings closer.

Record the full stereo mix over USB. **MASTER** changes the volume in your headphones and the speaker without changing the recording level.

[Install LOCAL on your FM-1](https://gjelly.com/LOCAL/install) · [What’s new in 1.01](https://github.com/aarongrando/LOCAL/releases/tag/v1.01)

**Using M-Flasher?** [Download LOCAL build 9408](https://github.com/aarongrando/LOCAL/releases/download/v1.01-build-9408/LOCAL-build-9408.fwsc). In the [desktop app](https://jvitkauskas.github.io/m-apps/flasher/guide/), choose **Install firmware** and select the downloaded file. It includes the sounds and artwork for all four places.

<details>
<summary>Help with Not Saved or CAN’T VERIFY</summary>

**NOT SAVED** means you can play, but LOCAL couldn’t save your changes. This can happen when another firmware has used the song area. Since build 9394, LOCAL leaves that data in place and starts with the default sounds.

**USB RESCUE** after installing an earlier LOCAL build? Connect just this FM-1 and [open the installer](https://gjelly.com/LOCAL/install). It can recognize a problem with the sounds or songs and offer to reinstall LOCAL.

**CAN’T VERIFY** means LOCAL couldn’t start. Leave the storage as it is. Take a picture of the whole screen and [get help](https://github.com/aarongrando/LOCAL/issues).

</details>

## Build the firmware

[Compiler setup](docs/BUILD.md) · [Build instructions and checksums](BUILD-REPRODUCIBILITY.txt) · [Firmware notes](tools/signe/README.md)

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

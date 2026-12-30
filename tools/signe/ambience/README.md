# The sound of the places

Two loops of different lengths carry the continuous sound. The quieter layer rises and falls slowly against the first. A third voice plays one passing sound, then leaves a gap. Cars and trains follow cues from the scene even if the screen is showing a different view.

| Place | Continuous | Passing |
| --- | --- | --- |
| PORTER ST | traffic, tyre wash | a car crossing from left to right, an occasional distant horn |
| DOWNSHORE | surf, low fire crackle | two short seabird calls |
| HUDSON | wind in the trees, rustling leaves | three phrases of birdsong |
| UNDERCITY | platform, motor | a train moving right to left, two turnstile clicks |

The hat has the first 1¾ seconds to itself. A faint layer fades in while the count continues. A tap brings the continuous sounds up by just over 3 dB. A short chord can do the same. When the music returns to the count, the level settles back with it. Hold a note or play a phrase to bring the place all the way up in about two seconds. A passing sound waits four to eight seconds from the start of play. In UNDERCITY the wait is four to five and a half seconds. Cars and trains then wait for the next cue from the scene. A tap on its own never brings one in. An old place fades out before the new one arrives. STOP starts the same short fade.

**AMBIANCE** on FX opens the loops and brings the calls closer and more often. Zero silences both. At the opening setting in each place the recordings sit 12 dB lower than in build 9279. Turn past 68 to bring them forward. From 100 up the original gain is unchanged. **RHYTHM** on HOME controls the drums. At the ends of the FX filter sweep, the place recedes by 12 dB. USB records the stereo mix, including effects and the surroundings, even with MASTER at zero. MASTER controls the speaker and headphones.

**Instrument level.** Turn **SELECT** on **SEL**. This level is saved. It returns to 100% when you enter another place. It scales the band and effect tails before the recordings are added. At 127 you hear the full band. Zero leaves the place alone.

## Where it lives

The host uses `signe_ambience.bin` for eighteen losslessly packed 4-bit recordings at 4.8 to 9.6 kHz, the four Scale inlays, the title and the larger Moth faces. That 200,704-byte file also holds the 2,304-byte sound lookup table and padding.

The FM-1 takes one `.fwsc`. With updater 908 the program carries the lookup table at `0x92600–0x92eff`. Two resources have explicit destinations so M-Flasher can place them. `ambience-a.bin` holds horn, platform and motor at `0x94000–0x96fff`. `ambience-b.bin` holds the other fifteen recordings, artwork, fonts, title, directory and label at `0xb1000–0xddfff`. This leaves the entire settings sector at `0x93000`, the JamesOS project area and the LOCAL journal outside the two writes.

The 908 updater checks the existing contents before it changes a bank. It accepts the two earlier layouts from 9386 and recognized partial installs. It publishes the app header last.

Saved songs sit at `0xde000–0xdffff`. If that area is blank or holds valid songs, LOCAL saves as usual. If it holds another firmware’s data and no trace of a LOCAL song, the 908 updater installs and LOCAL plays without saving. It shows `NOT SAVED` while stopped and leaves those bytes alone. If a LOCAL song there is damaged, or sits beside other data, the updater refuses and the instrument starts in rescue. Updater 906 also refused another firmware’s data.

Stock M-Flasher writes the program first and may offer to replace other data in those two spans. Resume an interrupted install with the same package. A return to 9386 needs the dedicated 907 updater and the matching installer. The original 905 package cannot move a split bank back.

The private read `0x6e [72]` reports the matching set ID as a little-endian word (zero if absent). The next four bytes hold ambiance gain, continuous level, passing activity and flags. Bit 0 indicates the ambience engine is running, bit 1 the count. A running engine can still be silent during the initial delay or with Ambiance closed. The high nibble records the startup check. A value of 0 means unread, 1 an erased label, 2 unrelated data, 3 an interrupted write, 4 another set, 5 a mismatch between direct and mapped reads, 6 or 7 a checksum failure in the first or second region, 8 a usable set and 9 a lookup table mismatch. The FM-1 reads the label via SPI before configuring the sample window and checking both regions and the lookup table at startup.

## Making it again

The original ADPCM bank is included as `original.bin`. The packed sounds, pictures and lettering used by the installer are in `signe_ambience.bin`. From the root, `node tools/signe/scale/pack.cjs tools/signe/ambience/original.bin` regenerates the bank.

The source recordings come from the [BigSoundBank CC0 library](https://bigsoundbank.com/). Keep these fifteen source numbers with the cuts.

- PORTER ST uses 0608 and 0260.
- DOWNSHORE uses 0266, [0030 fireplace](https://bigsoundbank.com/fireplace-1-s0030.html) and [0267 sea waves and seagulls](https://bigsoundbank.com/sea-waves-and-seagulls-s0267.html).
- HUDSON uses [0907 wind in a shrub](https://bigsoundbank.com/wind-in-shrub-s0907.html), 0904, [1672 robin](https://bigsoundbank.com/robin-6-s1672.html) and 3572.
- UNDERCITY uses 0957, [3039 platform](https://bigsoundbank.com/metro-stopping-and-starting-1-s3039.html), [3041 train](https://bigsoundbank.com/metro-stopping-and-starting-2-s3041.html), [3595 subway underpass](https://bigsoundbank.com/subway-underpass-1-s3595.html), 0795 and 3442. The loops combine two recordings each with short reflections. The passing train opens with a brake release and ends with the wheels on the rails.

To cut a new bank from the recordings listed above, supply your own 22,050 Hz mono 16-bit conversions in `wav/NNNN.wav`. The raw WAV files are separate from this repository. From their parent folder run `python3 path/to/shape.py` with NumPy. It also writes each decoded sound to `out/` for listening. To inspect the spectrum run `python3 path/to/sheet.py sheet.png` there. From the firmware root run `node tools/signe/scale/pack.cjs /path/to/ambience.bin` to generate the combined bank, map and small regular face. Use the included `original.bin` to reproduce the firmware bank.

Run the `run_signe` host runner once. Then from the firmware root run `python3 tools/signe/ambience/render.py OUTPUT` to play all four places, or append a place number from 0 to 3. Pick a fresh output folder. Each take includes a count, a repeated six-note phrase, the two controls alone and together, instrument level, a filter sweep and STOP. The three WAVs are the full mix, the identical band performance and the difference between them. The last includes any peak limiting on the combined signal.

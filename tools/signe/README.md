# LOCAL firmware

The FM-1 uses **LOCAL** for MIDI, USB audio and the screen reader. Firmware updates use the FM-1 hardware identity. The package identity is `FM-1_939` and the four-digit build number. Builds up to 9394 used `FM-1_967`, which JamesOS also uses. The application uses [1209:000C](https://pid.codes/1209/000C/) and the updater uses [1209:0002](https://pid.codes/1209/0002/). These IDs are shared and reserved for private use. Use assigned identifiers for distribution.

## Graphics and audio

- Run `python3 tools/signe/instruments.py` from the repository root to draw the 36 instruments in bank order.
- Run `python3 tools/signe/start/pack.py` to encode the 168 × 205 pixel title.
- The [build recipe](../../BUILD-REPRODUCIBILITY.txt) covers the scale artwork, fonts and combined bank. The [ambience notes](ambience/README.md) identify the source recordings.

## Small Music Models

Each locale uses its own weights for timing, articulation and the shape of a reply. The FM-1 stores the musician’s phrases separately from the weights. Building the firmware uses the included weights and requires no training data downloads.

The `tools/train_signe*.py` programs fit the tables in `firmware/src/`. The scripts that read the written scores use the host executable built by `python3 tests/run_signe.py`. For example, to regenerate the accent and pitch tables with NumPy, run

```sh
python3 tools/train_signe.py > build/weights.h
cmp firmware/src/signe_weights.h build/weights.h
```

The calls and responses in `exchanges.txt` and the variations in `returns.txt` are original playing examples. The recording profiles in `references.tsv` contain beat accents, unordered pitch changes and onset rates from Deezer previews and [AcousticBrainz](https://acousticbrainz.org/data). The catalog links identify the recordings.

The [SALAMI structural annotations](https://github.com/DDMAL/salami-data-public/tree/8e4f95d18a3ab628c53011fa5a43e9d3be27965d) are available under CC0. The source is Jordan B. L. Smith, J. Ashley Burgoyne, Ichiro Fujinaga, David De Roure and J. Stephen Downie (2011), *Design and creation of a large-scale database of structural annotations*, ISMIR, 555–560.

[POP909](https://github.com/music-x-lab/POP909-Dataset/tree/d83e6edba6872a704f5d3b8b32f5cb540088dae6) supplies the melody tracks for the shared continuation fit. See Wang et al. (2020), [POP909, A Pop-song Dataset for Music Arrangement Generation](https://arxiv.org/abs/2008.07142). The repository carries the [Music X Lab MIT license](https://github.com/music-x-lab/POP909-Dataset/blob/d83e6edba6872a704f5d3b8b32f5cb540088dae6/LICENSE). Only aggregate counts by fold are retained in `lines.tsv`.

For the nine-instrument tables, set `SIGNE_POP909` to the absolute path of the corresponding POP909 zip file. With Python, mido, NumPy and SciPy installed, run `sh tools/signe/band/rebuild.sh`. The bass trainer takes the resulting `tools/signe/band/_performance.npz` file as its first argument.

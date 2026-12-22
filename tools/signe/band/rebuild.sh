#!/bin/sh
# Fit the nine-instrument model from the POP909 annotations.
set -eu
cd "$(dirname "$0")"
ds_python="${FIT_PYTHON:-python3}"
midi_python="${MIDI_PYTHON:-python3}"
export VECLIB_MAXIMUM_THREADS=1 OPENBLAS_NUM_THREADS=1
"$midi_python" -B extract.py
"$midi_python" -B cases.py
"$ds_python" -B train.py

# SPDX-License-Identifier: GPL-3.0-only
"""Compare the reference Plaits waves and both oscillator outputs byte for byte."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "waves"
    outputs = []
    for variant in (0, 1):
        subprocess.run([
            "c++", "-std=c++14", "-O2", "-ffp-contract=off", "-DTEST",
            "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
            "-Dstmlib=plaits_stmlib", f"-DPLAITS_SIGNE_WAVES={variant}",
            "-Ifirmware/plaits", "-Ifirmware/src", "-Ifirmware/plaits/upstream",
            "tests/signe_wavetable.cc",
            "firmware/plaits/upstream/plaits/dsp/engine/wavetable_engine.cc",
            "firmware/plaits/upstream/plaits/resources.cc",
            "firmware/plaits/upstream/stmlib/dsp/units.cc", "-o", binary
        ], cwd=root, check=True)
        outputs.append(subprocess.check_output([binary]))
    if len(outputs[0]) != 192*264 + 2*60000*48*4 or outputs[0] != outputs[1]:
        raise SystemExit("Plaits waveform or oscillator output changed")
    print("All 192 addresses, 97 stored waves and 120000 main/aux blocks match")

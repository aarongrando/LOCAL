# SPDX-License-Identifier: GPL-3.0-only
"""Exercise reuse, invalidation and failure without a toolchain or a device."""
import sys
import contextlib
import io
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from unittest.mock import patch


sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))


def check_cache():
    import verified_compile as vc
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        cache, verify = root / 'cache', root / 'verify'
        driver = root / 'pi32v2/bin/clang'
        llvm = root / 'llvm/bin/clang'
        for tool in (driver, llvm):
            tool.parent.mkdir(parents=True)
            tool.write_bytes(b'compiler')
        verify.mkdir()
        args = [str(driver), '-save-temps=obj', '-O2', '-c', 'unit.c', '-o', 'unit.o']
        source = b'preprocessed input\n'
        calls = []
        failure = False

        def compiler(cmd, **kwargs):
            if '-E' in cmd:
                return subprocess.CompletedProcess(cmd, 0, source, b'')
            checking = '-verify-machineinstrs' in cmd
            calls.append(checking)
            obj = root / cmd[cmd.index('-o') + 1]
            obj.write_bytes(b'verified' if checking else b'raw')
            for ext in ('.i', '.s', '.bc'):
                (obj.parent / ('unit' + ext)).write_bytes(source)
            return subprocess.CompletedProcess(cmd, 0, 'Bad machine code' if failure and checking else '', '')

        def run(flags=args, directory=cache):
            calls.clear()
            vc.compile_verified(flags, root, str(verify), directory)
            return calls.copy()

        with patch.object(vc.subprocess, 'run', side_effect=compiler):
            assert run() == [False, True]
            assert (verify / 'unit.o.listing').is_file()
            (root / 'unit.o').write_bytes(b'postprocessed')
            (verify / 'unit.s').unlink()
            assert not run()
            assert (root / 'unit.o').read_bytes() == b'raw' and (verify / 'unit.s').read_bytes() == source
            assert (verify / 'unit.o.tmp.o').read_bytes() == b'raw'
            next(cache.rglob('*.zip')).write_bytes(b'truncated')
            assert run() == [False, True]
            assert run(args + ['-ffast-math']) == [False, True]
            assert run(directory=None) == [False, True]
            assert (verify / 'unit.o.tmp.o').read_bytes() == b'verified'
            # A truncated assembly line requires the full second compile.
            source = b'incomplete'
            assert run() == [False, True, True]
            assert not (verify / 'unit.o.listing').exists()
            assert (verify / 'unit.o.tmp.o').read_bytes() == b'verified'
            source = b'changed header\n'
            failure = True
            with contextlib.redirect_stderr(io.StringIO()):
                try:
                    run()
                except SystemExit as error:
                    assert 'machine verifier failed' in str(error)
                else:
                    raise AssertionError('accepted failed verification')
            assert not list(verify.glob('*.ok')) and list(verify.glob('*.FAIL'))
            failure = False
            assert run() == [False, True] and not list(verify.glob('*.FAIL'))
            assert not run()


if __name__ == "__main__":
    check_cache()

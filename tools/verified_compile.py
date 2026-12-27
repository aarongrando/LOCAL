# SPDX-License-Identifier: GPL-3.0-only
"""Reuse a matched native compiler + machine verifier pair plus any checked R3 scheduling.

The compiler's own saved preprocessor output must match the lookup input.
Each command keeps up to four input revisions for concurrent private worktrees. Missing, damaged or unwritable
cache entries cost a rebuild. Release and other uncached builds use no entries.

Private C and C++ units assemble once when both compilers write the same assembly.
The verifying lane still runs every compiler stage. It stops at its listing, and
the normal object stands for both lanes only if the two new listings are identical.
A matching private llvm-mc can assemble this common listing. Both runs still
use the pinned clang for preprocessing, optimization and code generation.
Unknown options, unsupported listings and missing tools keep the stock path.
"""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import zipfile
import zlib
from functools import lru_cache
from pathlib import Path

_lock = threading.Lock()
_resources = threading.Lock()
# The two longest units dominate an edit. Their normal and verifying compiles
# have independent outputs. Keep all other parallelism in the build driver.
_verifiers = ThreadPoolExecutor(max_workers=2)
# Objects that wrote each listing path in this process. Two objects can share a basename.
_owners = {}
# Directives that read another file, or that could assemble such a directive from pieces.
_EXTERNAL = re.compile(rb'\.(?:include|incbin|macro|altmacro|irpc?|rept?)\b', re.I)
# Clang expands inline .include and .incbin into its listing. Refuse them in the source too.
_INLINE_INPUT = re.compile(rb'\.(?:include|incbin)\b', re.I)
# Options known to give both lanes the same assembler step.
_PLAIN = re.compile(r'-(?:[DIU].+|O[0-3sz]?|std=.+|W[a-z0-9=+-]*|mcpu=r3|nostdinc|save-temps=obj|'
                    r'f(?:freestanding|wrapv|function-sections|data-sections|associative-math|fp-contract=(?:off|fast)|'
                    r'no-(?:addrsig|asynchronous-unwind-tables|builtin|exceptions|fast-math|rtti|signed-zeros|'
                    r'threadsafe-statics|trapping-math|unwind-tables)))')
_VALUED = ('-c', '-o', '-target', '-isystem', '-include')
# Clang also passes -mllvm to cc1as. For example -pi32v2-large-program changes
# the relocation of an unresolved call without changing its assembly spelling.
_CODEGEN = re.compile(r'-(?:(?:inline|unroll|outliner-benefit)-threshold=[0-9]+|'
                      r'enable-misched=false|enable-machine-outliner=always|post-RA-scheduler|pre-RA-sched=list-(?:burr|hybrid|ilp)|'
                      r'misched-prera-direction=bottomup|misched-regpressure=false|'
                      r'pi32v2-enable-(?:packetize|pair-sched)=false)')


def _digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


@lru_cache(None)
def _assembler(driver):
    """An optional standalone assembler, bound to one private host and its exact compiler."""
    kit = driver.parents[2]
    if kit.name not in ('pi32v2-llvm-23.1.6-pairfix3-macos-arm64', 'pi32v2-llvm-23.1.8-4-macos-arm64'):
        return None
    tool = kit / 'private/llvm-mc'
    try:
        note = json.loads((tool.parent / 'assembler.json').read_text())
        if (note.get('kit') == kit.name and note.get('version') == 1 and os.access(tool, os.X_OK)
                and note.get('launcher') == _digest(driver) and note.get('clang') == _digest(kit / 'llvm/bin/clang')
                and note.get('assembler') == _digest(tool)):
            return tool, note['assembler']
    except (OSError, ValueError, AttributeError):
        pass
    return None


@lru_cache(None)
def _compiler(driver):
    # pi32v2/bin/clang is a shell launcher. Fingerprint the actual LLVM binary too.
    h = hashlib.sha256()
    assembler = _assembler(driver)
    if assembler:
        h.update(assembler[1].encode())
    for path in (driver, driver.parents[2] / 'llvm/bin/clang', Path(__file__)):
        with path.open('rb') as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b''):
                h.update(block)
    return h.digest()


@lru_cache(None)
def _scheduler(root, driver):
    digest = hashlib.sha256()
    folder = root / 'firmware/plaits/build'
    # Earlier pinned versions shipped a single R3 script. Fingerprint
    # that script and every companion module present in this export.
    for f in (driver.parents[2] / 'llvm/bin/llvm-objdump', folder / 'r3_schedule.py',
              *(p for p in sorted(folder.glob('*.py')) if p.name != 'r3_schedule.py')):
        digest.update(f.name.encode() + b'\0')
        digest.update(hashlib.sha256(f.read_bytes()).digest())
    digest.update(sys.version.encode())
    return digest.digest()


def _moth_dep(cmd):
    return '-MD' in cmd and '-DVOILE_ENGINE=1' in cmd and cmd[cmd.index('-c') + 1].startswith('standalone/')


def _entry(cmd, root, verified, directory, schedule):
    src = Path(cmd[cmd.index('-c') + 1])
    driver = Path(cmd[0])
    deps = _moth_dep(cmd)
    if (src.suffix not in ('.c', '.cc', '.S') or
            ('-save-temps=obj' not in cmd and src.suffix != '.S' and not deps) or not driver.is_absolute() or
            not str(driver).endswith('/pi32v2/bin/clang') or
            any(f.startswith(('@', '-g', '-fprofile', '-fplugin', '-flto', '-include-pch',
                              '-fmodules', '-M', '-Xclang', '--config')) for f in cmd
                if not (deps and f == '-MD'))):
        return None
    i = cmd.index('-o')
    obj = root / cmd[i + 1]
    pre = [a for a in cmd[:i] + cmd[i + 2:] if a not in ('-c', '-save-temps=obj')]
    if deps:
        # Always regenerate the dependency file from this export. The
        # board checks the live paths again, even on an object hit.
        pre.extend(['-MF', str(obj.with_suffix('.d')), '-MT', cmd[i + 1]])
    result = subprocess.run([*pre, '-E', '-Wno-unused-command-line-argument', '-Werror=date-time'],
                            cwd=root, capture_output=True)
    if result.returncode or result.stderr or not result.stdout or _INLINE_INPUT.search(result.stdout):
        return None
    # A build number affects only units that actually see it after preprocessing.
    flags = [a for a in cmd if not a.startswith(('-DFELUCCA_ID=', '-DAPP_VER='))]
    slot = hashlib.sha256(json.dumps(flags).encode()).hexdigest()
    with _lock:
        compiler = _compiler(driver)
        if schedule:
            if not __debug__ or os.environ.get('PYTHONOPTIMIZE'):
                return None
            compiler += _scheduler(root, driver)
    key = hashlib.sha256(compiler + slot.encode() + result.stdout).hexdigest().encode()
    ext = {'.c': '.i', '.cc': '.ii', '.S': '.s'}[src.suffix]
    # Assembly includes can escape C preprocessing. Limit reuse to plain
    # preprocessed assembly, with both assembler runs matching the same key.
    if src.suffix == '.S' and _EXTERNAL.search(result.stdout):
        return None
    files = {}
    for label, output in (('app', obj), ('verify', verified)):
        files[label + '.o'] = output
        if deps:
            continue
        for suffix in ((ext,) if src.suffix == '.S' else (ext, '.bc', '.s')):
            files[label + suffix] = output.parent / (src.stem + suffix)
    if schedule:
        files['scheduled.s'] = obj.parent / (src.stem + '.paired.s')
        files['original.o'] = obj.parent / (src.stem + '.before.o.bin')
    return Path(directory) / 'pairs' / slot / (key.decode() + '.zip'), key, files, result.stdout


def _proof(key, data):
    h = hashlib.sha256(key)
    for blob in data.values():
        h.update(hashlib.sha256(blob).digest())
    return h.hexdigest().encode()


def _restore(entry):
    path, key, files, pre = entry
    try:
        with zipfile.ZipFile(path) as archive:
            if 'scheduled.s' in files and 'scheduled.s' not in archive.namelist():
                files = {k: v for k, v in files.items() if k not in ('scheduled.s', 'original.o')}
            if not archive.comment.startswith(key) or archive.namelist() != [*files, 'warnings']:
                return False
            # Check the complete pair (including both listings) before publishing any file.
            data = {name: archive.read(name) for name in archive.namelist()}
            if archive.comment != key + _proof(key, data):
                return False
            warnings = data.pop('warnings').decode()
    except (OSError, EOFError, ValueError, zipfile.BadZipFile, zlib.error, RuntimeError):
        return False
    if not all(data.values()) or any(data[n] != pre for n in files if n.endswith(('.i', '.ii')) or (n.endswith('.s') and 'app.bc' not in files)):
        return False
    for name, output in files.items():
        output.write_bytes(data[name])
    sys.stderr.write(warnings)
    return True


def _save(entry, warnings):
    path, key, files, pre = entry
    data = {name: source.read_bytes() for name, source in files.items()}
    data['warnings'] = warnings.encode()
    if any(data[n] != pre for n in files if n.endswith(('.i', '.ii')) or (n.endswith('.s') and 'app.bc' not in files)):
        return
    if any(_EXTERNAL.search(data[n]) for n in files if n.endswith('.s')):
        return
    path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        new = Path(tmp) / 'pair.zip'
        with zipfile.ZipFile(new, 'w', zipfile.ZIP_DEFLATED, compresslevel=1) as archive:
            archive.comment = key + _proof(key, data)
            for name, blob in data.items():
                archive.writestr(name, blob)
        os.replace(new, path)
    # Keep a few branch variants of this exact command. Never sweep another
    # command or delete the new file, even on a coarse timestamp filesystem.
    others = (p for p in path.parent.glob('*.zip') if p != path)
    for stale in sorted(others, key=lambda p: p.stat().st_mtime_ns, reverse=True)[3:]:
        stale.unlink(missing_ok=True)


def _plain(cmd):
    """True for a saved-temps C or C++ compile made only of options checked for listing reuse."""
    # The C++ commands repeat -save-temps=obj, which has no further effect.
    if (Path(cmd[cmd.index('-c') + 1]).suffix not in ('.c', '.cc') or cmd.count('-c') != 1 or
            cmd.count('-o') != 1 or cmd.count('-target') > 1 or '-save-temps=obj' not in cmd):
        return False
    rest = iter(cmd[1:])
    for flag in rest:
        if flag in _VALUED:
            if next(rest, None) is None:
                return False
        elif flag == '-mllvm':
            if not _CODEGEN.fullmatch(next(rest, '')):
                return False
        elif flag == '-x':
            if next(rest, None) != 'c++':
                return False
        elif not _PLAIN.fullmatch(flag):
            return False
    return True


def _as_listing(cmd, path):
    result = ['-S' if arg == '-c' else arg for arg in cmd]
    result[result.index('-o') + 1] = str(path)
    return result


def _share_object(obj, listing, checked, verified, normal, verifying, assembler, root):
    """Publish the normal object as the verified one if both new listings are provably the same input."""
    if (normal.stdout, normal.stderr) != (verifying.stdout, verifying.stderr):
        return False  # For example, an assembler warning that only the normal lane can print.
    try:
        if any(p.is_symlink() or not p.is_file() for p in (listing, checked)):
            return False
        text = listing.read_bytes()
        if not text.endswith(b'\n') or text != checked.read_bytes() or _EXTERNAL.search(text):
            return False
        # Look after reading. A unit with the same basename registers before it writes.
        with _lock:
            if _owners.get(listing) != {obj}:
                return False
        if assembler:
            # Use the original commands if the standalone tool has any diagnostics.
            run = subprocess.run([str(assembler[0]), '-triple=pi32v2', '-mcpu=r3', '-filetype=obj',
                                  '-o', str(obj), str(listing)], cwd=root, capture_output=True)
            if run.returncode or run.stdout or run.stderr or not obj.is_file():
                return False
        if obj.is_symlink() or not obj.is_file():
            return False
        code = obj.read_bytes()
        if not code or (assembler and not code.startswith(b'\x7fELF')):
            return False
        verified.write_bytes(code)  # A copy, since R3 rewrites the normal object.
        return True
    except OSError:
        return False


def compile_verified(cmd, root, vdir, directory, schedule=False):
    src = Path(cmd[cmd.index('-c') + 1])
    # Plaits and Braids both compile resources.cc. Serialise just those
    # two pairs and retain each set of listings under its object basename.
    if directory and _moth_dep(cmd):
        # The generated bank lives under the export. Keep its include path
        # relative to the compiler's working directory, like all other inputs.
        cmd = [('-I' + f[len(str(root)) + 3:]) if f.startswith('-I' + str(root) + '/') else f for f in cmd]
    if directory and src.suffix == '.S' and '-save-temps=obj' not in cmd:
        cmd = cmd + ['-save-temps=obj']
    if src.name != 'resources.cc':
        return _run(cmd, root, vdir, directory, schedule)
    with _resources:
        result = _run(cmd, root, vdir, directory, schedule)
        obj = root / cmd[cmd.index('-o') + 1]
        for folder in (obj.parent, Path(vdir)):
            for suffix in ('.s', '.bc', '.ii'):
                name = folder / (src.stem + suffix)
                if name.is_file() and obj.stem != src.stem:
                    shutil.copyfile(name, folder / (obj.stem + suffix))
        return result


def _run(cmd, root, vdir, directory, schedule):
    """Run the normal and verifying commands, or restore both from one successful run."""
    i = cmd.index('-o')
    name = cmd[i + 1].replace('/', '__')
    verified = Path(vdir, name + '.tmp.o')
    marker = Path(vdir, name + '.ok')
    failed = Path(vdir, name + '.FAIL')
    reused = Path(vdir, name + '.reused')
    shared = Path(vdir, name + '.listing')
    for path in (marker, failed, reused, shared):
        path.unlink(missing_ok=True)
    src = Path(cmd[cmd.index('-c') + 1])
    obj = root / cmd[i + 1]
    listing, checked = obj.parent / (src.stem + '.s'), Path(vdir, src.stem + '.s')
    entry = None
    if directory:
        with _lock:
            _owners.setdefault(listing, set()).add(obj)
        try:
            entry = _entry(cmd, root, verified, directory, schedule)
        except OSError:
            pass
    if entry and _restore(entry):
        reused.write_bytes(entry[1] + b'\n')
        marker.write_text('rc=0\n')
        return ''
    verify = cmd[:i] + ['-o', str(verified)] + cmd[i + 2:] + ['-mllvm', '-verify-machineinstrs']
    normal, lane, assembler = cmd, verify, None
    if entry and _plain(cmd):
        try:
            # Neither lane may leave an earlier result behind.
            for path in (listing, checked, obj, verified):
                path.unlink(missing_ok=True)
            lane = _as_listing(verify, checked)
            if ('-target' in cmd and cmd[cmd.index('-target') + 1] == 'pi32v2' and '-mcpu=r3' in cmd
                    and src.name != 'resources.cc'):
                assembler = _assembler(Path(cmd[0]))
                if assembler:
                    normal = _as_listing(cmd, listing)
        except OSError:
            normal, lane, assembler = cmd, verify, None
    options = dict(cwd=root, capture_output=True, text=True)
    future = None
    if directory and src.name in ('dinghy.c', 'instrument_audio_unit.c', 'application.cc') and int(os.environ.get('JIELI_JOBS', 4)) > 1:
        future = _verifiers.submit(subprocess.run, lane, **options)
    r = subprocess.run(normal, **options)
    if future:
        rv = future.result()
    if r.returncode:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f'build: compiler failed for {cmd[i + 1]}')
    if not future:
        rv = subprocess.run(lane, **options)

    def require_verified(rv):
        diagnostics = rv.stdout + rv.stderr
        if rv.returncode or 'Bad machine code' in diagnostics:
            failed.write_text(f'rc={rv.returncode}\n' + diagnostics)
            sys.stderr.write(diagnostics)
            raise SystemExit(f'build: LLVM machine verifier failed for {cmd[i + 1]} (see {failed})')

    # A failure in the listing lane is final. The full command never gets to overrule it.
    require_verified(rv)
    if lane is not verify:
        if _share_object(obj, listing, checked, verified, r, rv, assembler, root):
            shared.write_text('llvm-mc\n' if assembler else 'rc=0\n')
        else:
            for path in (checked, verified):
                path.unlink(missing_ok=True)
            if assembler:
                for path in (listing, obj):
                    path.unlink(missing_ok=True)
                r = subprocess.run(cmd, **options)
                if r.returncode:
                    sys.stderr.write(r.stdout + r.stderr)
                    raise SystemExit(f'build: compiler failed for {cmd[i + 1]}')
            require_verified(subprocess.run(verify, **options))
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    if schedule:
        subprocess.run([sys.executable, '-B', 'firmware/plaits/build/r3_schedule.py',
                        Path(cmd[0]).parents[2] / 'llvm/bin', cmd[i + 1], src.stem], cwd=root, check=True)
        # Units outside the scheduler's list produce no extra files.
        if entry and not entry[2]['scheduled.s'].exists():
            del entry[2]['scheduled.s'], entry[2]['original.o']
    marker.write_text('rc=0\n')
    if entry and not r.stdout:
        try:
            # The play board's standalone objects have no compiler listings.
            # Keep their original single-pass code generation and compare
            # the full preprocessed inputs again after both invocations.
            if not _moth_dep(cmd) or _entry(cmd, root, verified, directory, schedule) == entry:
                _save(entry, r.stderr)
        except OSError as error:
            print(f'build: could not save verified object: {error}', file=sys.stderr)
    return r.stdout


def instrument_bank(root, output, directory):
    """Cache only the contents of the private play board's 128-record table."""
    cmd = ['c++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', 'standalone/lab/bank.cc']
    entry = None
    if directory:
        pre = subprocess.run([*cmd, '-E', '-Werror=date-time'], cwd=root, capture_output=True)
        if not pre.returncode and not pre.stderr and pre.stdout:
            try:
                compiler = Path(subprocess.check_output(
                    [cmd[0], '-print-prog-name=clang'], cwd=root, text=True).strip())
                if not compiler.is_absolute():
                    raise OSError('no absolute clang path')
                h = hashlib.sha256()
                with compiler.open('rb') as source:
                    for block in iter(lambda: source.read(1024 * 1024), b''):
                        h.update(block)
                key = hashlib.sha256(h.digest() + json.dumps(cmd).encode() + Path(__file__).read_bytes() + pre.stdout).digest()
                entry = Path(directory) / 'instrument-bank.bin'
            except (OSError, subprocess.CalledProcessError):
                entry = None
        if entry:
            try:
                blob = entry.read_bytes()
                if len(blob) > 32 and blob[:32] == hashlib.sha256(key + blob[32:]).digest():
                    print('Reused instrument bank', flush=True)
                    return blob[32:]
            except OSError:
                pass
    subprocess.run([*cmd, '-o', output], cwd=root, check=True)
    data = subprocess.check_output([output], cwd=root)
    if entry and len(data.splitlines()) == 128:
        try:
            entry.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=entry.parent) as tmp:
                new = Path(tmp) / 'bank'
                new.write_bytes(hashlib.sha256(key + data).digest() + data)
                os.replace(new, entry)
        except OSError as error:
            print(f'build: could not save instrument bank: {error}', file=sys.stderr)
    return data

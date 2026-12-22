#!/usr/bin/env python3
"""FM-1 installer adapter preserving duplicate CoreMIDI port names by index."""
import re
import sys
import time
import rtmidi
import fm1_install

def _base(name):
    """a port name without the index this adapter appends"""
    return re.sub(r' \[index \d+\]$', '', name)

class IndexedLink:
    def __init__(self, backend, name, index, output_index):
        self.backend, self.name = backend, name
        # Keep reception in RtMidi's native queue. CoreMIDI can hold its
        # receiver lock while invoking a Python callback. Opening another
        # input during the identity census then takes the GIL and waits
        # for that lock, while the callback waits for the GIL.
        self.inp, self.out = rtmidi.MidiIn(), rtmidi.MidiOut()
        self.inp.ignore_types(sysex=False, timing=True, active_sense=True)
        self.inp.open_port(index)
        try:
            self.out.open_port(output_index)
        except Exception:
            self.inp.close_port()
            raise
        time.sleep(fm1_install.DELAY['open'])
    @property
    def lost(self):
        # The index in the name moves when another unit comes or goes, while this endpoint stays open, so
        # the link counts as lost only when no port of its name is left at all.
        base = _base(self.name)
        return not any(_base(n) == base for n in self.backend.input_names())
    def send(self, packet):
        try:
            self.out.send_message(list(packet))
            return True
        except Exception:
            return False
    def read(self, timeout):
        deadline = time.monotonic() + max(timeout, 0)
        while True:
            event = self.inp.get_message()
            if event is not None:
                packet = event[0]
                if packet and packet[0] == 0xf0 and packet[-1] == 0xf7:
                    return bytes(packet)
            left = deadline - time.monotonic()
            if left <= 0:
                return None
            if event is None:
                time.sleep(min(0.001, left))
    def drain(self):
        while self.inp.get_message() is not None:
            pass
    def close(self):
        self.inp.close_port()
        self.out.close_port()

class IndexedBackend:
    @staticmethod
    def _ports(cls):
        obj = cls()
        try: return [f'{name} [index {i}]' for i, name in enumerate(obj.get_ports())]
        finally: del obj
    def input_names(self): return self._ports(rtmidi.MidiIn)
    def output_names(self): return self._ports(rtmidi.MidiOut)
    def open(self, in_name, out_name):
        def index(name):
            match = re.search(r' \[index (\d+)\]$', name)
            if not match: raise ValueError('Expected indexed MIDI endpoint')
            return int(match.group(1))
        return IndexedLink(self, in_name, index(in_name), index(out_name))

if __name__ == '__main__':
    sys.exit(fm1_install.main(backend=IndexedBackend()))

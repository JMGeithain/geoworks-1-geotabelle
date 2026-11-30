#!/usr/bin/env python3
"""Native 1.x object resources assembled from the supplied Bounce UI templates.

Produces object resources only, not a complete application or a working sheet.
No UIC/GEOS 2 object format is involved. The eventual process class must handle
the emitted menu messages and the view's native exposed/input messages.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import struct

BASE = Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location('native_inspector', BASE / 'pm-backport/native-binary/inspect_geodes.py')
inspector = importlib.util.module_from_spec(spec)
spec.loader.exec_module(inspector)


def word(b, off):
    return struct.unpack_from('<H', b, off)[0]


class Block:
    def __init__(self, data):
        self.header = bytearray(data[:word(data, 2)])
        self.count = word(data, 10)
        self.chunks = {}
        for i in range(self.count):
            handle = word(data, 2) + i * 2
            offset = word(data, handle)
            if offset == 0xffff:
                self.chunks[handle] = bytearray()  # allocated empty chunk
            elif offset != 0:
                length = word(data, offset - 2)
                assert offset + length - 2 <= len(data)
                self.chunks[handle] = bytearray(data[offset:offset + length - 2])
        assert 0x20 in self.chunks
        self.flags = dict((0x20 + i * 2, data) for i, data in enumerate(self.chunks[0x20][:self.count]))

    def put(self, handle, payload, flags):
        self.chunks[handle] = bytearray(payload)
        self.flags[handle] = flags
        self.count = max(self.count, (handle - 0x20) // 2 + 1)

    def pack(self):
        table = word(self.header, 2)
        self.count += self.count % 2  # handle-table allocation is four-byte aligned
        self.chunks[0x20] = bytearray(self.flags.get(table + i * 2, 0) for i in range(self.count))
        result = bytearray(self.header)
        result.extend(bytes(self.count * 2))
        for i in range(self.count):
            handle = table + i * 2
            if handle not in self.chunks:
                continue
            payload = self.chunks[handle]
            if not payload:
                struct.pack_into('<H', result, handle, 0xffff)
                continue
            assert len(result) % 4 == 0
            result.extend(struct.pack('<H', len(payload) + 2))
            struct.pack_into('<H', result, handle, len(result))
            result.extend(payload)
            while len(result) % 4:
                result.append(0xcc)
        logical_size = len(result)
        result.extend(bytes((-len(result)) % 16))
        struct.pack_into('<H', result, 8, logical_size)
        struct.pack_into('<H', result, 10, self.count)
        # This is the observed native resource-size word, at 0x14. Preserve
        # all other native header bytes rather than using the later header.
        struct.pack_into('<H', result, 0x14, len(result))
        return bytes(result)


def setword(b, off, val):
    struct.pack_into('<H', b, off, val)


def moniker(text, mnemonic=0xff):
    return struct.pack('<HHBB', 1, 0, 0, mnemonic) + text.encode('mac_roman') + b'\0'


# GeoTabelle: German menu texts; English names stay internal action keys.
GERMAN_LABELS = {
    'Open': 'Öffnen', 'Save': 'Sichern', 'Save As': 'Sichern unter',
    'Import WQ1': 'Quattro-WQ1 importieren', 'Export WQ1': 'Als Quattro-WQ1 exportieren',
    'Close': 'Schließen', 'Bar Chart': 'Säulendiagramm', 'Line Chart': 'Liniendiagramm',
    'File': 'Datei', 'Graph': 'Diagramm'}


def generate(target, output, title='GeoTabelle', action_base=0x0c00):
    bounce = inspector.inspect(target / 'WORLD/EXTRAS/BOUNCE.GEO')
    note = inspector.inspect(target / 'WORLD/NOTEPAD.GEO')
    bounce_bytes = (target / 'WORLD/EXTRAS/BOUNCE.GEO').read_bytes()
    note_bytes = (target / 'WORLD/NOTEPAD.GEO').read_bytes()
    def resource(file, info, n):
        row = info['resources'][n]
        return file[row['file_offset']:row['file_offset'] + row['size']]
    source = Block(resource(bounce_bytes, bounce, 3))
    notepad = Block(resource(note_bytes, note, 7))
    interface = Block(resource(bounce_bytes, bounce, 3))
    primary = bytearray(source.chunks[0x24])
    view = bytearray(source.chunks[0x38])
    assert word(primary, 2) == 0x58 and word(view, 2) == 0x4b
    interaction_template = notepad.chunks[0x32]
    trigger_template = notepad.chunks[0x38]
    assert word(interaction_template, 2) == 0x50
    assert word(trigger_template, 2) == 0x44

    # Preserve the expected primary/view chunk handles and the application
    # block's existing cross-resource links. Clear unused status controls.
    interface.chunks = {0x20: bytearray(), 0x22: bytearray(), 0x24: primary, 0x26: bytearray(moniker(title)),
                        0x28: source.chunks[0x28], 0x38: view}
    interface.flags = {0x20: 0, 0x22: 2, 0x24: 3, 0x26: 2, 0x28: 2, 0x38: 7}
    interface.count = 14
    setword(primary, 0x10, 0x2a)
    setword(primary, 0x12, 0x4000)
    setword(view, 0x0c, 0x25)
    setword(view, 0x0e, 0x4000)
    # BOUNCE's animation view is not focusable. Native TETRIS's keyboard
    # pane adds bit 0010; MOTIF R18:0826 explicitly tests it before granting
    # the view focus. The field is Gen-part+26, initially payload+2E.
    setword(view, 0x2e, word(view, 0x2e) | 0x0010)
    # GeoTabelle: 0x32/0x34 is the start and minimum size, 0x36/0x38 the
    # maximum (Bounce: 200x70 and 612x792). Start small enough for a 640x480
    # desktop, but allow the window to grow on larger screens.
    setword(view, 0x32, 600)
    setword(view, 0x34, 330)
    setword(view, 0x36, 1600)
    setword(view, 0x38, 1200)

    next_handle = 0x3a
    def allocate(payload, flags):
        nonlocal next_handle
        handle = next_handle
        next_handle += 2
        interface.put(handle, payload, flags)
        return handle

    actions = {}
    # GeoTabelle: German labels. Action numbers follow list positions.
    file_commands = ['Open', 'Save', 'Save As', 'Import WQ1', 'Export WQ1', 'Close']
    graph_commands = ['Bar Chart', 'Line Chart']
    menus = [(0x2a, 'File', file_commands), (allocate(b'', 3), 'Graph', graph_commands)]
    setword(primary, 0x10, menus[0][0])
    for menu_index, (menu_handle, name, commands) in enumerate(menus):
        menu = bytearray(interaction_template)
        label = allocate(moniker(GERMAN_LABELS.get(name, name), 0), 2)
        menu_hints = allocate(notepad.chunks[0x36], 2)
        setword(menu, 0x0c, menus[menu_index + 1][0] if menu_index + 1 < len(menus) else 0x38)
        setword(menu, 0x0e, 0x4000)
        setword(menu, 0x14, label)
        setword(menu, 0x16, 0)
        setword(menu, 0x18, menu_hints)
        handles = []
        for command in commands:
            trigger = bytearray(trigger_template)
            h = allocate(trigger, 3)
            label = allocate(moniker(GERMAN_LABELS.get(command, command), 0), 2)
            message = action_base + len(actions)
            actions[command] = {'message': message, 'resource': 3, 'chunk': h}
            setword(trigger, 0x10, 0)
            setword(trigger, 0x12, 0)
            setword(trigger, 0x14, label)
            setword(trigger, 0x16, 0)
            setword(trigger, 0x18, 0)
            setword(trigger, 0x1c, 0)
            setword(trigger, 0x1e, 0x1000)  # native process pseudo-handle
            setword(trigger, 0x20, message)
            interface.put(h, trigger, 3)
            handles.append(h)
        for i, h in enumerate(handles):
            trigger = interface.chunks[h]
            setword(trigger, 0x0c, handles[i + 1] if i + 1 < len(handles) else menu_handle | 1)
            setword(trigger, 0x0e, 0x4000)
        setword(menu, 0x10, handles[0])
        setword(menu, 0x12, 0x4000)
        interface.put(menu_handle, menu, 3)

    app = Block(resource(bounce_bytes, bounce, 4))
    app.put(0x28, moniker(title), 2)
    obj = app.chunks[0x22]
    assert obj[0x1e:0x22] == b'BONC'
    obj[0x1e:0x22] = b'GTAB'
    output.mkdir(parents=True, exist_ok=True)
    (output / 'INTERFACE.bin').write_bytes(interface.pack())
    (output / 'APP.bin').write_bytes(app.pack())
    manifest = {'status': 'Object resources only; native process handlers and complete application packing are required.',
                'native_ui_protocol': '693.0', 'kernel_protocol': '622.3',
                'template': bounce['path'], 'template_sha256': bounce['sha256'],
                'interface_resource': 3, 'application_resource': 4,
                'primary_chunk': 0x24, 'view_chunk': 0x38, 'app_chunk': 0x22,
                'native_class_exports': {'GenPrimary': 0x58, 'GenView': 0x4b, 'GenApplication': 0x47, 'GenInteraction': 0x50, 'GenTrigger': 0x44},
                'actions': actions, 'title': title,
                'resource_relocations': {'3': [{'info': 0x23, 'extra': 0, 'target': 0}], '4': [{'info': 0x23, 'extra': 0, 'target': 0}]},
                'limits': ['UI popup and trigger templates inferred from native Notepad Edit/Cut objects; integrated execution test required.', 'This generator does not implement Save/Save As dialogs or spreadsheet logic.', 'Custom action message IDs must match the new native process class.']}
    (output / 'object-scaffold.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({'interface_bytes': len(interface.pack()), 'app_bytes': len(app.pack()), 'actions': actions}, indent=2))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('target', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--title', default='GeoTabelle')
    p.add_argument('--action-base', type=lambda s:int(s,0), default=0x0c00)
    a = p.parse_args()
    generate(a.target, a.output, a.title, a.action_base)

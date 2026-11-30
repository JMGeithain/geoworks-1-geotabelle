#!/usr/bin/env python3
"""Add native 1.2 document controls to the object-only spreadsheet scaffold.

The process must implement the native document callbacks. This file does not
provide file I/O or a complete application and must be execution-tested.
"""
import argparse
import importlib.util
import json
from pathlib import Path
from native_toolbar import add_toolbar

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('objects', HERE / 'build_object_scaffold.py')
objects = importlib.util.module_from_spec(spec)
spec.loader.exec_module(objects)


def generate(target, output, title='GeoTabelle', controller_resource=3,
             default_filename='Tabelle.GSS', toolbar=False):
    objects.generate(target, output, title, 0x0c00)
    interface = objects.Block((output / 'INTERFACE.bin').read_bytes())
    note_path = target / 'WORLD/NOTEPAD.GEO'
    note = objects.inspector.inspect(note_path)
    binary = note_path.read_bytes()
    def note_block(number):
        r = note['resources'][number]
        return objects.Block(binary[r['file_offset']:r['file_offset'] + r['size']])
    doc_block = note_block(6)
    main_block = note_block(7)
    filebox = bytearray(main_block.chunks[0x28])
    controller = bytearray(doc_block.chunks[0x22])
    assert len(filebox) == 225 and objects.word(filebox, 2) == 44
    assert len(controller) == 52 and objects.word(controller, 2) == 97
    assert objects.word(controller, 0x26) == 98
    filebox_handle = 0x2a
    controller_handle = 0x80 if controller_resource == 3 else 0x22
    name_handle, no_file_handle, default_handle = 0x82, 0x84, 0x86
    old_menu = interface.chunks[filebox_handle]
    old_graph_handle = objects.word(old_menu, 0x0c)
    # Reuse the genuine native Interaction and the existing WQ1 triggers to
    # expose transfers beside the automatic File menu. Their action numbers
    # remain 0C03 and 0C04, as expected by the process bridge.
    transfer_handle, transfer_label_handle = 0x88, 0x8a
    transfer = bytearray(old_menu)
    objects.setword(transfer, 0x0c, old_graph_handle)
    objects.setword(transfer, 0x14, transfer_label_handle)
    objects.setword(transfer, 0x10, 0x4c)
    for trigger_handle, sibling in [(0x4c, 0x50), (0x50, transfer_handle | 1)]:
        trigger = interface.chunks[trigger_handle]
        objects.setword(trigger, 0x0c, sibling)
        objects.setword(trigger, 0x0e, 0x4000)
    interface.put(transfer_handle, transfer, 3)
    interface.put(transfer_label_handle, objects.moniker('Übertragen', 0), 2)
    # Match the original Notepad placement: the UI44 file box is a child of
    # the primary and emits its own native File menu and filename dialogs.
    objects.setword(filebox, 0x0c, transfer_handle)
    objects.setword(filebox, 0x0e, 0x4000)
    objects.setword(filebox, 0xd9, no_file_handle)
    objects.setword(filebox, 0xdb, default_handle)
    objects.setword(filebox, 0xdd, controller_handle)
    objects.setword(filebox, 0xdf, 0x4000 if controller_resource == 3 else 0x1000 | controller_resource)
    objects.setword(controller, 0x22, name_handle if controller_resource == 3 else 0x24)
    objects.setword(controller, 0x28, 0)
    objects.setword(controller, 0x2a, 0x1000)
    objects.setword(controller, 0x2c, filebox_handle)
    objects.setword(controller, 0x2e, 0x4000 if controller_resource == 3 else 0x1003)
    interface.put(filebox_handle, filebox, 3)
    if controller_resource == 3:
        interface.put(controller_handle, controller, 3)
        interface.put(name_handle, b'Tabelle\0', 2)
    else:
        # Preserve the original Notepad model block's process-thread ownership.
        # This resource must have native flags 0x041A rather than UI's 0x145A.
        objects.setword(doc_block.header, 0, controller_resource)
        doc_block.put(controller_handle, controller, 3)
        doc_block.put(0x24, b'Tabelle\0', 2)
        (output / 'DOCUMENT.bin').write_bytes(doc_block.pack())
    interface.put(no_file_handle, b'Unbenannt\0', 2)
    interface.put(default_handle, default_filename.encode('ascii') + b'\0', 2)
    toolbar_manifest = None
    if toolbar:
        root = Path(__file__).resolve().parents[3]
        toolbar_manifest = add_toolbar(interface, objects, target,
            root / 'spreadsheet/upstream/geocalc/originals', filebox_handle)
    (output / 'INTERFACE.bin').write_bytes(interface.pack())
    manifest = json.loads((output / 'object-scaffold.json').read_text())
    manifest['status'] = 'Unexecuted native document-UI resource scaffold. Process callbacks and full application packing are required.'
    manifest['filebox'] = {'resource': 3, 'chunk': filebox_handle, 'ui_class_export': 44,
                           'command_messages': {'New': 0x4200, 'Open': 0x4201, 'Save': 0x4202, 'Save As': 0x4203, 'Close': 0x4204, 'Revert': 0x4205}}
    manifest['document_controller'] = {'resource': controller_resource, 'chunk': controller_handle, 'ui_class_export': 97, 'document_factory_class': 98}
    manifest['default_filename'] = default_filename
    if toolbar_manifest:
        manifest['toolbar'] = toolbar_manifest
        # The enhanced graph menu replaces the original two-command scaffold.
        # Record reachable commands under their final labels and exact optrs.
        manifest['actions'].pop('Bar Chart', None)
        for menu in toolbar_manifest['menus']:
            commands = list(menu['commands'])
            for submenu in menu.get('submenus', []):
                commands.extend(submenu['commands'])
            for command in commands:
                manifest['actions'][command['name']] = dict(command)
    manifest['transfer_menu'] = {'resource': 3, 'chunk': transfer_handle,
        'actions': {name: manifest['actions'][name] for name in ['Import WQ1', 'Export WQ1']}}
    if controller_resource != 3:
        manifest['extra_resource'] = {'resource': controller_resource, 'flags': 0x041a,
            'filename': 'DOCUMENT.bin', 'relocations': [{'info': 0x23, 'extra': 0, 'offset': 0}]}
        manifest['resource_relocations'][str(controller_resource)] = [{'info': 0x23, 'extra': 0, 'target': 0}]
    manifest['required_process_callbacks'] = {
        '0x0123': 'New-document callback. Native Notepad records CX:DX document-controller optr and clears contents; returns carry clear.',
        '0x0124': 'Read callback. BP is opened file handle; CX:DX is model/document optr. Return carry clear on success.',
        '0x0125': 'Ordinary Save write callback. BP is current opened file handle; native Notepad writes, returns AX=FFFF and preserves write carry.',
        '0x0128': 'Save As preflight callback; may be called with new opened BP file handle. Native Notepad returns AX=FFFF and carry clear.',
        '0x0129': 'Save As/new-handle write callback. BP is new opened file handle; native Notepad truncates then writes contents; return carry clear on success.',
        '0x012C/0x012D': 'Close/revert transition callbacks; inspect native Notepad before assigning exact symbolic names.'}
    manifest['limits'] += ['File-box UI44 messages and document-controller UI97 messages are NOT interchangeable.', 'Native File-box Save As is 0x4203; UI97 forwards 0x4203 into a close operation.', 'Custom Open/Save/Save As/Close trigger objects remain unreachable; their 0x0C00/01/02/05 actions are unused by this variant. Native FileBox commands replace them.']
    (output / 'object-scaffold.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({'native_document_interface_bytes': len(interface.pack()), 'filebox_chunk': filebox_handle, 'controller_resource': controller_resource, 'controller_chunk': controller_handle}, indent=2))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('target', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--title', default='GeoTabelle')
    p.add_argument('--controller-resource', type=lambda value: int(value, 0), default=3,
                   help='3 merges the controller into UI; use 13 for the process-owned final application resource.')
    p.add_argument('--default-filename', default='Tabelle.GSS')
    p.add_argument('--toolbar', action='store_true')
    a = p.parse_args()
    generate(a.target, a.output, a.title, a.controller_resource, a.default_filename, a.toolbar)

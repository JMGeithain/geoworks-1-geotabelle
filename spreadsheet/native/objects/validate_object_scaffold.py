#!/usr/bin/env python3
"""Validate hand-packed native object links independently of runtime execution."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from build_object_scaffold import Block, word


def validate(directory):
    raw = (directory / 'INTERFACE.bin').read_bytes()
    manifest = json.loads((directory / 'object-scaffold.json').read_text())
    toolbar = manifest['toolbar']
    block = Block(raw)
    reached = set()
    classes = Counter()
    child_links = 0

    def walk(handle):
        nonlocal child_links
        assert handle not in reached, f'Repeated/cyclic object {handle:04X}'
        reached.add(handle)
        payload = block.chunks[handle]
        assert block.flags[handle] & 1, f'Object flag missing at {handle:04X}'
        if word(payload, 0) == 0x3001:
            # GeoTabelle: PrintControl of the spool library (import 1); its
            # generic links are 2 bytes later and it has no children.
            assert word(payload, 2) == 1 and word(payload, 0x12) == 0, handle
            classes['1001'] += 1
            return
        assert word(payload, 0) == 0x3000, f'Non-native UI class at {handle:04X}'
        ui_class = word(payload, 2)
        assert ui_class in (44, 68, 75, 80, 84, 85, 86, 88), (handle, ui_class)  # 85: GenTextDisplay of the help windows
        classes[str(ui_class)] += 1
        for offset in (0x14, 0x18):
            data_handle = word(payload, offset)
            assert not data_handle or data_handle in block.chunks, (handle, offset, data_handle)
        child = word(payload, 0x10)
        if not child:
            return
        assert word(payload, 0x12) == 0x4000, f'External child at {handle:04X}'
        while True:
            child_links += 1
            walk(child)
            link = 0x0e if word(block.chunks[child], 0) == 0x3001 else 0x0c
            sibling = word(block.chunks[child], link)
            assert word(block.chunks[child], link + 2) == 0x4000
            if sibling & 1:
                assert sibling == handle | 1, (child, sibling, handle)
                break
            child = sibling

    walk(manifest['primary_chunk'])
    assert set(toolbar['primary_child_chain']) <= reached
    assert toolbar['document_tools_chunk'] == 0x90
    save = next(control for control in toolbar['controls'] if control['name'] == 'Save')
    # GeoTabelle: the document group holds two rows; Save starts the first.
    first_row = word(block.chunks[0x90], 0x10)
    assert word(block.chunks[first_row], 0x10) == save['chunk']
    for control in toolbar['controls']:
        payload = block.chunks[control['chunk']]
        for offset, key in [(0x1c, 'output_chunk'), (0x1e, 'output_handle'), (0x20, 'message')]:
            assert word(payload, offset) == control[key], (control['name'], key)
    dialog = toolbar['range_dialog']
    assert word(block.chunks[dialog['text_chunk']], 2) == 86
    text_handle = word(block.chunks[dialog['text_chunk']], 0x1c)
    assert bytes(block.chunks[text_handle]) == dialog['default_text'].encode('ascii') + b'\0'
    assert word(block.chunks[dialog['text_chunk']], 0x28) == dialog['maximum_characters']
    for handle, message, output_chunk, output_handle in [
            (0x216, dialog['apply_message'], 0, 0x1000),
            (0x218, dialog['dismiss_message'], dialog['dialog_chunk'], 0x4000)]:
        payload = block.chunks[handle]
        assert word(payload, 0x20) == message
        assert word(payload, 0x1c) == output_chunk
        assert word(payload, 0x1e) == output_handle
    return {
        'status': 'PASS: static native resource consistency; runtime behavior is separate',
        'interface_file': str(directory / 'INTERFACE.bin'),
        'interface_bytes': len(raw), 'sha256': hashlib.sha256(raw).hexdigest(),
        'reachable_objects': len(reached), 'child_links': child_links,
        'native_ui_class_counts': dict(sorted(classes.items(), key=lambda item: int(item[0]))),
        'toolbar_controls': len(toolbar['controls']),
        'toolbar_document_group': toolbar['document_tools_chunk'],
        'primary_child_chain': toolbar['primary_child_chain'],
        'range_dialog': dialog, 'font_evidence': toolbar['font_evidence']}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--report', type=Path)
    arguments = parser.parse_args()
    result = validate(arguments.directory)
    text = json.dumps(result, indent=2) + '\n'
    if arguments.report:
        arguments.report.write_text(text)
    print(text, end='')

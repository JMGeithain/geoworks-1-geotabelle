#!/usr/bin/env python3
"""Native1.x toolbar and menus using supplied Viewer/Notepad objects."""
import struct
from pathlib import Path
from native_bitmap_art import read_art, native_moniker, scale_mono_vertical
import helptext


# GeoTabelle: stacked column chart tool, drawn in the style of GeoCalc's
# mkrColumn.ui (15 x 15, 4 bit with mask; '.' = transparent, hex = colour):
# three stacked columns blue / light red / green on the dithered background.
STACK_ART = [
    '.0f7f7f7f7f7f7f',
    '.07f7f7f7f7f7f7',
    '.0f7f7f7f7f22ff',
    '.07f7f7f7ff22f7',
    '.0f7f7f22ff22ff',
    '.07f7ff22f7cc77',
    '.0f22ff22ffccff',
    '.0f22f7ccf7ccf7',
    '.0fccffccffccff',
    '.07cc7f99f799f7',
    '.0fccff99ff99ff',
    '.07997f99f799f7',
    '.0f99ff99ff99ff',
    '.00000000000000',
    '...............']


def stack_art():
    mask_bytes, pixel_bytes = 2, 8
    pixels = bytearray()
    for row in STACK_ART:
        mask = bytearray(mask_bytes)
        color = bytearray(pixel_bytes)
        for x, ch in enumerate(row):
            if ch == '.':
                continue
            mask[x // 8] |= 0x80 >> (x % 8)
            color[x // 2] |= int(ch, 16) << (4 if x % 2 == 0 else 0)
        pixels += mask + color
    tc = {'name': 'StackTCMoniker', 'width': 15, 'height': 15, 'color': True,
          'mask_bytes': mask_bytes, 'pixel_bytes': pixel_bytes, 'pixels': bytes(pixels),
          'source': 'native_toolbar.py STACK_ART'}
    return {'StackTCMoniker': tc}


def mono_from_color(art):
    """Monochrome tool moniker from a 4-bit masked one: every visible pixel
    that is not white or light grey becomes black."""
    stride = art['mask_bytes'] + art['pixel_bytes']
    out_stride = (art['width'] + 7) // 8
    pixels = bytearray()
    for y in range(art['height']):
        row = art['pixels'][y * stride:(y + 1) * stride]
        bits = bytearray(out_stride)
        for x in range(art['width']):
            visible = (row[x // 8] >> (7 - x % 8)) & 1
            value = (row[art['mask_bytes'] + x // 2] >> (4 if x % 2 == 0 else 0)) & 15
            if visible and value not in (7, 15):
                bits[x // 8] |= 0x80 >> (x % 8)
        pixels += bits
    return {'name': art['name'].replace('TC', 'TM'), 'width': art['width'],
            'height': art['height'], 'color': False, 'mask_bytes': 0,
            'pixel_bytes': out_stride, 'pixels': bytes(pixels),
            'source': art.get('source', ''), 'derivation': 'mono_from_color'}


# GeoTabelle: visible German texts of the text-only toolbar buttons.
TOOL_LABELS = {'New': 'Neu', 'Open': 'Öffnen', 'Save': 'Sichern',
    'Clear': 'Löschen', 'Cut': 'Ausschn.', 'Copy': 'Kopieren',
    'Paste': 'Einfügen', 'Undo': 'Zurück', 'Stack': 'Stapel'}
# Menu titles and the index of their mnemonic character. The automatic
# file menu is 'Datei' (D) in German GeoWorks.
MENU_LABELS = {'Edit': ('Bearbeiten', 0), 'Format': ('Format', 0),
    'Font': ('Schrift', 0), 'Graph': ('Diagramm', 3), 'Help': ('Hilfe', 0)}


HERE_HELP = Path(__file__).resolve().parent


def _object(ordinal, sibling=0, child=0, moniker=0, hints=0, states=0xc000):
    """Native 1.x Gen object header (same layout as the SDK's base())."""
    return struct.pack('<14H', 0x3000, ordinal, 0, 8, 0, 0,
                       sibling, 0x4000 if sibling else 0, child, 0x4000 if child else 0,
                       moniker, 0, hints, states)


def add_help_dialog(block, native, base, menu_label, mnemonic, title, source, paging):
    """Help dialog with GenTextDisplay, taken over from GeoZeit/Zeichensatz
    Tabelle (tools/postbuild.pl there). Returns the dialog chunk; its sibling
    link is set by the caller."""
    h = {name: base + 2 * i for i, name in enumerate(
        ['dlg', 'dlgm', 'dlgh', 'text', 'texth', 'txt', 'crun', 'cel', 'prun', 'pel',
         'bar', 'barh', 'up', 'upm', 'dn', 'dnm', 'cl', 'clm'])}
    for handle in h.values():
        assert handle not in block.chunks, 'help dialog chunk %04X in use' % handle
    runs = helptext.build(source, title, h['cel'], h['pel'])
    put = block.put
    put(h['dlg'], _object(80, child=h['text'], moniker=h['dlgm'], hints=h['dlgh']) + bytes([0x42]), 3)
    put(h['dlgm'], native.moniker(menu_label, mnemonic), 2)
    put(h['dlgh'], struct.pack('<8H', 0x4041, 0x10, 0x10c7, 0x1081, 0, 0, 0x8300, 0x8300), 2)
    put(h['text'], _object(85, sibling=h['bar'], hints=h['texth']) +
        struct.pack('<10H', h['txt'], h['crun'], h['prun'], 0, 0, 0x00c2, 0xffff, 0, 0x01c0, 16) +
        bytes([0x22, 0xc2]), 3)
    put(h['texth'], struct.pack('<4H', 0x4200, 8, 0x600f, 0), 2)
    for name in ('txt', 'crun', 'cel', 'prun', 'pel'):
        put(h[name], runs[name], 2)
    first = h['up'] if paging else h['cl']
    put(h['bar'], _object(80, sibling=h['dlg'] | 1, child=first, hints=h['barh']) + bytes([0x82]), 3)
    put(h['barh'], struct.pack('<2H', 0x4042, 4), 2)
    if paging:
        put(h['up'], _object(68, sibling=h['dn'], moniker=h['upm']) + struct.pack('<3H', h['text'], 0x4000, 0x226b), 3)
        put(h['upm'], native.moniker('Seite hoch'), 2)
        put(h['dn'], _object(68, sibling=h['cl'], moniker=h['dnm']) + struct.pack('<3H', h['text'], 0x4000, 0x226c), 3)
        put(h['dnm'], native.moniker('Seite runter'), 2)
    # ESC closes the help window too (as in Zeichensatz Tabelle): moniker byte
    # FEh marks the cancel button, plus the ESC accelerator 0F1Bh.
    close = bytearray(_object(68, sibling=h['bar'] | 1, moniker=h['clm'], states=0xc080) + struct.pack('<3H', 0, 0, 0))
    native.setword(close, 0x16, 0x0f1b)
    put(h['cl'], bytes(close), 3)
    put(h['clm'], native.moniker('Schlie\u00dfen', 0xfe), 2)
    return h['dlg']


# GeoTabelle: "Info ueber GeoTabelle" in the Datei menu, styled like the info
# dialog of BeispielApp / Zeichensatz Tabelle. Like "Page Setup" in GeoPlanner
# 1.x, a GenSummons with hint 4047h directly under the primary appears in the
# file menu of the UI44 file box and opens itself. Inside: a GenView of fixed
# size (output = process; app/info_de.c paints the centred texts, the bridge
# InfoExposed draws the JME logo) and the reply bar with OK (default 4003h,
# state 80h closes, accelerator ESC, moniker byte FEh = cancel button;
# message 0C02h: InfoClose in the bridge).
# INFO_DIALOG in native/build_bridge.py must be INFO_HANDLES['dlg'].
INFO_HANDLES = {name: 0x2a0 + 2 * i for i, name in enumerate(
    ['dlg', 'dlgm', 'dlgh', 'iview', 'bar', 'barh', 'ok', 'okm', 'okh'])}
INFO_SIZE = (360, 262)


def add_info_dialog(block, native, filebox_chunk):
    h = INFO_HANDLES
    for handle in h.values():
        assert handle not in block.chunks, 'info chunk %04X in use' % handle
    put = block.put
    # Into the Datei menu exactly like "Page Setup" in GeoPlanner 1.x: a
    # GenSummons with hint 4047h directly under the primary is shown by the UI
    # as an entry of the file menu built by the UI44 file box, and opens
    # itself. (A trigger with 4047h or children of the file box are ignored.)
    # The caller links it into the primary's child chain after the file box.
    dialog = bytearray(_object(84, sibling=0x88, child=h['iview'], moniker=h['dlgm'],
                               hints=h['dlgh']) + bytes([0x62] + [0] * 10 + [0x80]))
    native.setword(dialog, 0x0e, 0x4000)
    put(h['dlg'], bytes(dialog), 3)
    put(h['dlgm'], native.moniker('Info \u00fcber GeoTabelle', 0), 2)
    put(h['dlgh'], struct.pack('<6H', 0x4047, 4, 0x401d, 4, 0x402a, 4), 2)
    view = bytearray(block.chunks[0x38])
    assert native.word(view, 2) == 75
    native.setword(view, 0x0c, h['bar'])
    native.setword(view, 0x0e, 0x4000)
    for offset, value in ((0x32, INFO_SIZE[0]), (0x34, INFO_SIZE[1]),
                          (0x36, INFO_SIZE[0]), (0x38, INFO_SIZE[1])):
        native.setword(view, offset, value)
    put(h['iview'], bytes(view), 7)
    put(h['bar'], _object(80, sibling=h['dlg'] | 1, child=h['ok'], hints=h['barh']) + bytes([2]), 3)
    put(h['barh'], struct.pack('<2H', 0x4042, 4), 2)
    ok = bytearray(_object(68, sibling=h['bar'] | 1, moniker=h['okm'], hints=h['okh'], states=0xc080) +
                   struct.pack('<3H', 0, 0x1000, 0x0c02))
    native.setword(ok, 0x16, 0x0f1b)
    put(h['ok'], bytes(ok), 7)
    put(h['okm'], native.moniker('OK', 0xfe), 2)
    put(h['okh'], struct.pack('<2H', 0x4003, 4), 2)
    return h['dlg']


PRINT_HANDLES = {'pc': 0x2c0, 'pch': 0x2c2}


def add_print_control(block, native, controller_chunk=0x22, controller_resource=13):
    """PrintControl of the spool library (import 1) exactly as in Notizblock
    (WORLD\\NOTEPAD.GEO resource 7 chunk 2Eh): attributes 2Ch, "Drucken..."
    with dialog. It sends 0C44h with the print GString to the process and asks
    the document controller for the document name. Hint 4047h places it in
    the Datei menu. Its generic part starts 2 bytes later than that of UI
    objects: the sibling link is at 0Eh/10h (set by the caller)."""
    h = PRINT_HANDLES
    for handle in h.values():
        assert handle not in block.chunks, 'print chunk %04X in use' % handle
    pc = struct.pack('<5H', 0x3001, 1, 0, 0x0a, 0x1f) + struct.pack(
        '<10H', 0, 0, 0, 0, 0, 0, 0, 0, h['pch'], 0xc000) + bytes([2]) + struct.pack(
        '<20H', 0, 0, 0x2c, 1, 1, 0, 0x7fff, 0, 0x240, 0x2d0, 0, 0, 0, 0, 0x0c44, 1, 0, 0x1000,
        controller_chunk, 0x1000 | controller_resource)
    assert len(pc) == 71
    block.put(h['pc'], pc, 3)
    block.put(h['pch'], struct.pack('<8H', 0x4005, 4, 0x4047, 4, 0x4006, 4, 0x4007, 4), 2)
    return h['pc']


def add_toolbar(block, native, target, source_root, filebox_chunk=0x2a):
    """Insert native controls before View38; return exact integration metadata.

    File controls address the native FileBox. Document tools address the new
    GeoSheet process only; no Viewer custom-class/action routing is copied.
    """
    viewer_path = Path(target) / 'WORLD/VIEWER.GEO'
    viewer = native.inspector.inspect(viewer_path)
    data = viewer_path.read_bytes()
    row = viewer['resources'][13]
    source = native.Block(data[row['file_offset']:row['file_offset'] + row['size']])
    row_template = source.chunks[0x26]
    row_hints = source.chunks[0x28]
    trigger_template = source.chunks[0x3a]
    assert native.word(row_template, 2) == 80
    assert native.word(trigger_template, 2) == 68 and len(trigger_template) == 34
    handle = max(block.chunks) + 2

    def alloc(payload, flags=2):
        nonlocal handle
        result = handle
        handle += 2
        block.put(result, payload, flags)
        return result

    def interaction():
        obj = bytearray(row_template)
        native.setword(obj, 0x14, 0)
        native.setword(obj, 0x16, 0)
        native.setword(obj, 0x18, alloc(row_hints))
        return obj

    toolbar_handle = alloc(b'', 3)
    file_group_handle = alloc(b'', 3)
    doc_group_handle = alloc(b'', 3)
    toolbar, file_group, doc_group = interaction(), interaction(), interaction()
    native.setword(toolbar, 0x0c, 0x38)
    native.setword(toolbar, 0x0e, 0x4000)
    native.setword(toolbar, 0x10, file_group_handle)
    native.setword(toolbar, 0x12, 0x4000)
    native.setword(file_group, 0x0c, doc_group_handle)
    native.setword(file_group, 0x0e, 0x4000)
    native.setword(doc_group, 0x0c, toolbar_handle | 1)
    native.setword(doc_group, 0x0e, 0x4000)

    library_art = Path(source_root) / 'Library/Spreadsheet/Art'
    app_art = Path(source_root) / 'Appl/GeoCalc/Art'
    source_specs = {
        'Edit': (app_art / 'mkrSSTool.ui', 'SSTool'),
        'Column': (library_art / 'mkrColumn.ui', 'Column'),
        'Bar': (library_art / 'mkrBar.ui', 'Bar'),
        'Line': (library_art / 'mkrLine.ui', 'Line'),
        'Pie': (library_art / 'mkrPie.ui', 'Pie'),
        'Area': (library_art / 'mkrArea.ui', 'Area'),
        'Scatter': (library_art / 'mkrScatter.ui', 'Scatter')}
    # GeoTabelle: tool art as in GeoCalc under FreeGEOS (upstream/freegeos-art).
    free_art = Path(__file__).resolve().parents[2] / 'upstream/freegeos-art/Library'
    source_specs.update({
        'New': (free_art / 'SpecUI/CommonUI/CArt/mkrNew.ui', 'New'),
        'Open': (free_art / 'SpecUI/CommonUI/CArt/mkrOpen.ui', 'Open'),
        'Save': (free_art / 'SpecUI/CommonUI/CArt/mkrSave.ui', 'Save'),
        'Clear': (free_art / 'User/Art/mkrDelete.ui', 'Delete'),
        'Cut': (free_art / 'User/Art/mkrCut.ui', 'Cut'),
        'Copy': (free_art / 'User/Art/mkrCopy.ui', 'Copy'),
        'Paste': (free_art / 'User/Art/mkrPaste.ui', 'Paste'),
        'Undo': (free_art / 'User/Art/mkrUndo.ui', 'Undo'),
        'Stack': (None, 'Stack')})

    def icon(name):
        path, prefix = source_specs[name]
        images = stack_art() if path is None else read_art(path)
        tc = images[prefix + 'TCMoniker']
        tm = images.get(prefix + 'TMMoniker') or mono_from_color(tc)
        tcga = images.get(prefix + 'TCGAMoniker') or scale_mono_vertical(tm, 10)
        color = alloc(native_moniker(tc))
        mono = alloc(native_moniker(tm))
        cga = alloc(native_moniker(tcga, True))
        # Native Viewer uses six-byte moniker-list entries, with no2.x header.
        return alloc(struct.pack('<HHHHHHHHH',
            0x10c6, color, 0x4000, 0x10c1, mono, 0x4000,
            0x10e1, cga, 0x4000))

    # Message IDs are those explicitly assigned by the native bridge owner.
    specs = [
        ('New', 0x4200, filebox_chunk, 0x4000, 'New', file_group_handle),
        ('Open', 0x4201, filebox_chunk, 0x4000, 'Open', file_group_handle),
        ('Save', 0x4202, filebox_chunk, 0x4000, 'Save', doc_group_handle),
        ('Edit', 0x0c08, 0, 0x1000, 'Edit', doc_group_handle),
        ('Clear', 0x0c09, 0, 0x1000, 'Clear', doc_group_handle),
        ('Cut', 0x0c0b, 0, 0x1000, 'Cut', doc_group_handle),
        ('Copy', 0x0c0a, 0, 0x1000, 'Copy', doc_group_handle),
        ('Paste', 0x0c0c, 0, 0x1000, 'Paste', doc_group_handle),
        ('Undo', 0x0c0d, 0, 0x1000, 'Undo', doc_group_handle),
        ('Column', 0x0c06, 0, 0x1000, 'Column', doc_group_handle),
        ('Bar', 0x0c10, 0, 0x1000, 'Bar', doc_group_handle),
        ('Line', 0x0c07, 0, 0x1000, 'Line', doc_group_handle),
        ('Pie', 0x0c11, 0, 0x1000, 'Pie', doc_group_handle),
        ('Area', 0x0c12, 0, 0x1000, 'Area', doc_group_handle),
        ('Scatter', 0x0c13, 0, 0x1000, 'Scatter', doc_group_handle),
        ('Stack', 0x0c14, 0, 0x1000, 'Stack', doc_group_handle)]
    controls = []
    group_children = {}
    for group_handle, group in [(file_group_handle, file_group), (doc_group_handle, doc_group)]:
        children = []
        for name, message, chunk, output, image, parent in specs:
            if parent != group_handle:
                continue
            obj = bytearray(trigger_template)
            own = alloc(obj, 3)
            moniker = icon(image) if image else alloc(native.moniker(TOOL_LABELS.get(name, name)))
            native.setword(obj, 0x14, moniker)
            native.setword(obj, 0x16, 0)
            native.setword(obj, 0x18, 0)
            native.setword(obj, 0x1c, chunk)
            native.setword(obj, 0x1e, output)
            native.setword(obj, 0x20, message)
            block.put(own, obj, 3)
            children.append(own)
            controls.append({'name': name, 'resource': 3, 'chunk': own,
                'message': message, 'output_chunk': chunk, 'output_handle': output,
                'moniker_chunk': moniker, 'original_bitmap_art': image,
                'label': name if image is None else None})
        native.setword(group, 0x10, children[0])
        native.setword(group, 0x12, 0x4000)
        for index, child in enumerate(children):
            obj = block.chunks[child]
            native.setword(obj, 0x0c, children[index + 1] if index + 1 < len(children) else group_handle | 1)
            native.setword(obj, 0x0e, 0x4000)
        block.put(group_handle, group, 3)
        group_children[group_handle] = children
    # GeoTabelle: the document tools form two rows (editing tools, then the
    # chart tools), so the window also fits smaller desktops. The document
    # group keeps its handle R3:0090 (enabled/disabled by the bridge) and is
    # oriented vertically by leaving out the horizontal hint 402Bh.
    vertical_hints = bytearray()
    position = 0
    while position < len(row_hints):
        hint, size = native.word(row_hints, position), native.word(row_hints, position + 2)
        assert size >= 4
        if hint != 0x402b:
            vertical_hints += row_hints[position:position + size]
        position += size
    kids = group_children[doc_group_handle]
    names = {control['chunk']: control['name'] for control in controls}
    split = next(i for i, chunk in enumerate(kids) if names[chunk] == 'Column')
    rows = [(alloc(b'', 3), part) for part in (kids[:split], kids[split:])]
    for index, (row_handle, part) in enumerate(rows):
        obj = interaction()
        native.setword(obj, 0x0c, rows[index + 1][0] if index + 1 < len(rows) else doc_group_handle | 1)
        native.setword(obj, 0x0e, 0x4000)
        native.setword(obj, 0x10, part[0])
        native.setword(obj, 0x12, 0x4000)
        for j, chunk in enumerate(part):
            native.setword(block.chunks[chunk], 0x0c, part[j + 1] if j + 1 < len(part) else row_handle | 1)
            native.setword(block.chunks[chunk], 0x0e, 0x4000)
        block.put(row_handle, obj, 3)
    native.setword(doc_group, 0x10, rows[0][0])
    native.setword(doc_group, 0x18, alloc(bytes(vertical_hints)))
    block.put(doc_group_handle, doc_group, 3)
    block.put(toolbar_handle, toolbar, 3)
    # Preserve all native menu children and insert before the existing view.
    predecessor = None
    for own, obj in block.chunks.items():
        if own != toolbar_handle and block.flags.get(own, 0) & 1 and len(obj) >= 0x10 and native.word(obj, 0x0c) == 0x38:
            assert predecessor is None, 'Multiple existing view siblings'
            predecessor = own
    assert predecessor is not None
    native.setword(block.chunks[predecessor], 0x0c, toolbar_handle)
    # Allocate toolbar first so its lifecycle optr is stable at R3:0090.
    # Menus use the already tested native Notepad popup template and ordinary
    # UI44 triggers, never Viewer's application-specific command subclasses.
    menu_template = bytearray(block.chunks[0x3a])
    popup_hints = bytes(block.chunks[native.word(menu_template, 0x18)])
    # GeoTabelle: German menus. Internal names stay English (manifest keys);
    # MENU_LABELS gives the visible title and its mnemonic character index.
    menu_definitions = [
        ('Edit', [
            ('Zelle bearbeiten', 0x0c08), ('Löschen', 0x0c09), ('Ausschneiden', 0x0c0b),
            ('Kopieren', 0x0c0a), ('Einfügen', 0x0c0c), ('Rückgängig', 0x0c0d),
            ('Alles markieren', 0x0c0e)]),
        ('Format', [
            ('Standard', 0x0c20), ('Fest (2 Stellen)', 0x0c21),
            ('Prozent (2 Stellen)', 0x0c22), ('Währung (2 Stellen)', 0x0c23),
            ('Wissenschaftlich (2 Stellen)', 0x0c24), ('Linksbündig', 0x0c25),
            ('Zentriert', 0x0c26), ('Rechtsbündig', 0x0c27),
            ('Fett', 0x0c28), ('Kursiv', 0x0c29), ('Unterstrichen', 0x0c2a),
            ('Schmale Spalten (8)', 0x0c39), ('Normale Spalten (12)', 0x0c3a),
            ('Breite Spalten (20)', 0x0c3b), ('Gitternetz zeigen', 0x0c3c),
            ('Gitternetz ausblenden', 0x0c3d)]),
        ('Font', [
            ('URW Roman 10 Punkt', 0x0c30), ('URW Roman 12 Punkt', 0x0c31),
            ('URW Roman 14 Punkt', 0x0c32), ('URW Sans 10 Punkt', 0x0c33),
            ('URW Sans 12 Punkt', 0x0c34), ('URW Sans 14 Punkt', 0x0c35),
            ('URW Mono 10 Punkt', 0x0c36), ('URW Mono 12 Punkt', 0x0c37),
            ('URW Mono 14 Punkt', 0x0c38)]),
        ('Graph', [
            ('Säulendiagramm', 0x0c06), ('Balkendiagramm (waagerecht)', 0x0c10),
            ('Liniendiagramm', 0x0c07), ('Kreisdiagramm', 0x0c11),
            ('Flächendiagramm', 0x0c12), ('Punktdiagramm (XY)', 0x0c13),
            ('Gestapelte Säulen', 0x0c14)]),
        # The help menu holds two real help dialogs, built below.
        ('Help', [])]
    menus = []
    for name, commands in menu_definitions:
        own = 0x3a if name == 'Graph' else alloc(b'', 3)
        obj = bytearray(menu_template)
        label, mnemonic = MENU_LABELS[name]
        native.setword(obj, 0x14, alloc(native.moniker(label, mnemonic)))
        native.setword(obj, 0x16, 0)
        native.setword(obj, 0x18, alloc(popup_hints))
        children = []
        menu_controls = []
        for label, message in commands:
            trigger = bytearray(trigger_template)
            child = alloc(trigger, 3)
            native.setword(trigger, 0x14, alloc(native.moniker(label)))
            # Exact native GeoWrite/Notepad accelerator words. Register them
            # once in the Edit menu, leaving toolbar copies unaccelerated.
            shortcut = {0x0c0a: 0xaf98, 0x0c0b: 0x9f9a, 0x0c0c: 0x9f98}
            native.setword(trigger, 0x16, shortcut.get(message, 0) if name == 'Edit' else 0)
            native.setword(trigger, 0x18, 0)
            native.setword(trigger, 0x1c, 0)
            native.setword(trigger, 0x1e, 0x1000)
            native.setword(trigger, 0x20, message)
            block.put(child, trigger, 3)
            children.append(child)
            menu_controls.append({'name': label, 'resource': 3,
                'chunk': child, 'message': message})
        for index, child in enumerate(children):
            native.setword(block.chunks[child], 0x0c,
                children[index + 1] if index + 1 < len(children) else own | 1)
            native.setword(block.chunks[child], 0x0e, 0x4000)
        native.setword(obj, 0x10, children[0] if children else 0)
        native.setword(obj, 0x12, 0x4000)
        block.put(own, obj, 3)
        menus.append({'name': name, 'resource': 3, 'chunk': own,
            'commands': menu_controls})
    # Keep the format popup short enough for VGA by cascading page presets.
    page_handle = alloc(b'', 3)
    page = bytearray(menu_template)
    native.setword(page, 0x14, alloc(native.moniker('Seite', 0)))
    native.setword(page, 0x16, 0)
    native.setword(page, 0x18, alloc(popup_hints))
    page_commands = []
    for label, message, width, height in [
            ('A4 hoch', 0x0c42, 595, 842),
            ('A4 quer', 0x0c43, 842, 595),
            ('US-Letter hoch', 0x0c40, 612, 792),
            ('US-Letter quer', 0x0c41, 792, 612)]:
        trigger = bytearray(trigger_template)
        own = alloc(trigger, 3)
        native.setword(trigger, 0x14, alloc(native.moniker(label)))
        native.setword(trigger, 0x16, 0)
        native.setword(trigger, 0x18, 0)
        native.setword(trigger, 0x1c, 0)
        native.setword(trigger, 0x1e, 0x1000)
        native.setword(trigger, 0x20, message)
        block.put(own, trigger, 3)
        page_commands.append({'name': label, 'resource': 3, 'chunk': own,
            'message': message, 'width_points': width, 'height_points': height,
            'margins_points': 36})
    for index, command in enumerate(page_commands):
        native.setword(block.chunks[command['chunk']], 0x0c,
            page_commands[index + 1]['chunk'] if index + 1 < len(page_commands) else page_handle | 1)
        native.setword(block.chunks[command['chunk']], 0x0e, 0x4000)
    native.setword(page, 0x10, page_commands[0]['chunk'])
    native.setword(page, 0x12, 0x4000)
    format_menu = next(menu for menu in menus if menu['name'] == 'Format')
    native.setword(block.chunks[format_menu['commands'][-1]['chunk']], 0x0c, page_handle)
    native.setword(page, 0x0c, format_menu['chunk'] | 1)
    native.setword(page, 0x0e, 0x4000)
    block.put(page_handle, page, 3)
    format_menu['submenus'] = [{'name': 'Page', 'resource': 3,
        'chunk': page_handle, 'commands': page_commands}]

    # Clone the native Viewer's manual New-file dialog, including its ordinary
    # editable UI86 text and button row. This avoids Viewer's custom class6
    # address fields and the automatic buffered-dialog callback conventions.
    r = viewer['resources'][26]
    dialog_source = native.Block(data[r['file_offset']:r['file_offset'] + r['size']])
    range_dialog, range_text, range_buttons = 0x210, 0x212, 0x214
    range_apply, range_cancel = 0x216, 0x218
    assert handle <= range_dialog, 'Fixed native range handles overlap menus'
    dialog = bytearray(dialog_source.chunks[0x22])
    text = bytearray(dialog_source.chunks[0x2e])
    buttons = bytearray(dialog_source.chunks[0x3c])
    apply = bytearray(dialog_source.chunks[0x40])
    cancel = bytearray(dialog_source.chunks[0x46])
    assert native.word(dialog, 2) == 84 and len(dialog) == 40
    assert native.word(text, 2) == 86 and len(text) == 57
    native.setword(dialog, 0x0c, 0x38)
    native.setword(dialog, 0x0e, 0x4000)
    native.setword(dialog, 0x10, range_text)
    native.setword(dialog, 0x12, 0x4000)
    native.setword(dialog, 0x14, 0x21a)
    native.setword(dialog, 0x18, 0x21c)
    native.setword(text, 0x0c, range_buttons)
    native.setword(text, 0x0e, 0x4000)
    native.setword(text, 0x14, 0x21e)
    native.setword(text, 0x18, 0x222)
    native.setword(text, 0x1c, 0x220)
    native.setword(text, 0x28, 31)
    native.setword(buttons, 0x0c, range_dialog | 1)
    native.setword(buttons, 0x0e, 0x4000)
    native.setword(buttons, 0x10, range_apply)
    native.setword(buttons, 0x12, 0x4000)
    native.setword(buttons, 0x18, 0x224)
    for obj, sibling, moniker, hint, chunk, output, message in [
            (apply, range_cancel, 0x226, 0x228, 0, 0x1000, 0x0c3e),
            (cancel, range_buttons | 1, 0x22a, 0, range_dialog, 0x4000, 0x419b)]:
        native.setword(obj, 0x0c, sibling)
        native.setword(obj, 0x0e, 0x4000)
        native.setword(obj, 0x14, moniker)
        native.setword(obj, 0x18, hint)
        native.setword(obj, 0x1c, chunk)
        native.setword(obj, 0x1e, output)
        native.setword(obj, 0x20, message)
    range_trigger = bytearray(trigger_template)
    edit_menu = next(menu for menu in menus if menu['name'] == 'Edit')
    native.setword(range_trigger, 0x0c, edit_menu['chunk'] | 1)
    native.setword(range_trigger, 0x0e, 0x4000)
    native.setword(range_trigger, 0x14, 0x22e)
    native.setword(range_trigger, 0x18, 0)
    native.setword(range_trigger, 0x1c, range_dialog)
    native.setword(range_trigger, 0x1e, 0x4000)
    native.setword(range_trigger, 0x20, 0x4197)
    native.setword(block.chunks[edit_menu['commands'][-1]['chunk']], 0x0c, 0x22c)
    edit_menu['commands'].append({'name': 'Bereich markieren...', 'resource': 3,
        'chunk': 0x22c, 'message': 0x4197, 'output_chunk': range_dialog,
        'output_handle': 0x4000})
    for own, payload, flags in [
            (range_dialog, dialog, 3), (range_text, text, 3),
            (range_buttons, buttons, 3), (range_apply, apply, 3),
            (range_cancel, cancel, 3),
            (0x21a, native.moniker('Zellbereich markieren'), 2),
            (0x21c, dialog_source.chunks[0x24], 2),
            (0x21e, native.moniker('Bereich (A1:D20):'), 2),
            (0x220, b'A1:D20\0', 2), (0x222, dialog_source.chunks[0x34], 2),
            (0x224, dialog_source.chunks[0x3e], 2),
            (0x226, native.moniker('Übernehmen', 0), 2),
            (0x228, dialog_source.chunks[0x44], 2),
            (0x22a, native.moniker('Abbrechen', 0xfe), 2),
            (0x22c, range_trigger, 3),
            (0x22e, native.moniker('Bereich markieren...'), 2)]:
        block.put(own, payload, flags)
    # GeoTabelle: real GeoWorks 1 help windows as in GeoZeit. A GenInteraction
    # (attributes 42h) in the Hilfe menu opens by itself as a dialog. Inside:
    # a GenTextDisplay with character and paragraph runs (helptext.py) and the
    # buttons Seite hoch / Seite runter (226Bh/226Ch to the text) and Schliessen.
    help_menu = next(menu for menu in menus if menu['name'] == 'Help')
    help_dialogs = [
        add_help_dialog(block, native, 0x240, 'Hilfe zu GeoTabelle', 0,
                        'GeoTabelle – Hilfe', HERE_HELP / 'help_de.txt', True)]
    native.setword(block.chunks[help_menu['chunk']], 0x10, help_dialogs[0])
    native.setword(block.chunks[help_dialogs[0]], 0x0c, help_menu['chunk'] | 1)
    info_dialog = add_info_dialog(block, native, filebox_chunk)
    for dialog in help_dialogs:
        native.setword(block.chunks[dialog], 0x0e, 0x4000)
    help_menu['help_dialogs'] = help_dialogs
    # Primary: automatic File, Transfer, Edit, Format, Font, Graph, tools, view.
    print_control = add_print_control(block, native)
    chain = [filebox_chunk, print_control, info_dialog, 0x88] + [menu['chunk'] for menu in menus] + [toolbar_handle, range_dialog, 0x38]
    for current, sibling in zip(chain, chain[1:]):
        link = 0x0e if current == print_control else 0x0c
        native.setword(block.chunks[current], link, sibling)
        native.setword(block.chunks[current], link + 2, 0x4000)
    font_info = []
    for family, filename, expected_id in [
            ('URW Roman', 'ROMAN.FNT', 0x1000),
            ('URW Sans', 'SANS.FNT', 0x1200),
            ('URW Mono', 'MONO.FNT', 0x1a00)]:
        font_path = Path(target) / 'FONT' / filename
        header = font_path.read_bytes()[:33]
        assert header[:4] == b'BSWF'
        font_id = struct.unpack_from('<H', header, 8)[0]
        font_name = header[13:].split(b'\0')[0].decode('ascii')
        assert (font_id, font_name) == (expected_id, family)
        font_info.append({'font_file': filename, 'font_id': font_id,
            'name': font_name, 'header_id_offset': 8, 'header_name_offset': 13})
    return {'status': 'Native toolbar/menu resource layout; runtime test required.',
        'resource': 3, 'chunk': toolbar_handle, 'document_tools_chunk': doc_group_handle,
        'file_tools_chunk': file_group_handle,
        'controls': controls,
        'menus': menus, 'primary_child_chain': chain,
        'document_menu_chunks': [menu['chunk'] for menu in menus],
        'font_evidence': font_info,
        'range_dialog': {'resource': 3, 'dialog_chunk': range_dialog,
            'text_chunk': range_text, 'ui_text_class': 86,
            'maximum_characters': 31, 'default_text': 'A1:D20',
            'initiate_message': 0x4197, 'dismiss_message': 0x419b,
            'apply_message': 0x0c3e, 'get_text_message': 0x2204,
            'get_text_buffer': 'CX:DX', 'get_text_length': 'CX'},
        'enabled_messages': {'enable': 0x41bc, 'disable': 0x41bd, 'dl': 1},
        'limits': ['All toolbar controls use bitmap monikers (GeoCalc/FreeGEOS art, stacked chart drawn).',
                   'Native1.x tooltip behavior is not assumed; menu names remain available.',
                   'Bridge should enable/disable document_tools_chunk with its document lifecycle.']}

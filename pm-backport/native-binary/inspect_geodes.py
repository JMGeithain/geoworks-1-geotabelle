#!/usr/bin/env python3
"""Read-only native GEOS 1.x / GEOS 2.x geode inventory (standard library).

Published definitions: Tools/include/os90File.h, geode.h and Tools/glue/geo.c.
DOS MZ kernels are recorded separately and are not treated as ordinary geodes.
"""
import argparse
import collections
import csv
import hashlib
import json
from pathlib import Path
import struct


FLAGS = {1: "MEM_SWAP", 2: "DISCARDED", 4: "DEBUG", 8: "LMEM",
         0x10: "SWAPABLE", 0x20: "DISCARDABLE", 0x40: "SHARED", 0x80: "FIXED",
         0x100: "CONFORMING", 0x200: "CODE", 0x400: "OBJECT", 0x800: "READ_ONLY", 0x1000: "UI"}
SOURCES = {0: "kernel", 1: "library", 2: "resource"}
TYPES = {0: "FAR_PTR", 1: "OFFSET", 2: "SEGMENT", 3: "HANDLE", 4: "CALL", 5: "LAST_XIP_HANDLE"}


def csv_out(path, rows):
    if not rows:
        return
    with path.open("w", newline="", encoding="utf-8") as fp:
        w = csv.DictWriter(fp, fieldnames=list(rows[0]))
        w.writeheader()
        w.writerows(rows)


def inspect(path):
    b = path.read_bytes()
    result = {"path": str(path), "size": len(b), "sha256": hashlib.sha256(b).hexdigest()}
    u16 = lambda off: struct.unpack_from("<H", b, off)[0]
    words = lambda off, count: list(struct.unpack_from(f"<{count}H", b, off))
    if b[:2] == b"MZ":
        names = ["last_page_bytes", "pages", "relocation_count", "header_paragraphs", "min_allocation_paragraphs", "max_allocation_paragraphs", "initial_ss", "initial_sp", "checksum", "initial_ip", "initial_cs", "relocation_table_offset", "overlay_number"]
        result.update(format="DOS MZ executable", mz_header=dict(zip(names, words(2, 13))),
                      limitation="No routine-table or kernel protocol location is inferred from an embedded GEOS signature. Kernel exports need a symbol/layout map or validated disassembly.")
        result["mz_header"]["load_image_file_offset"] = result["mz_header"]["header_paragraphs"] * 16
        return result
    if b[:4] == b"\xc7E\xcfS":
        version, header, bias = 1, 200, 0
        longname, file_release, file_protocol = 32, 8, 16
        executable_file_type = 0
    elif b[:4] == b"\xc7E\xc1S":
        version, header, bias = 2, 256, 256
        longname, file_release, file_protocol = 4, 44, 52
        executable_file_type = 1
    else:
        result.update(format="unrecognized", signature_hex=b[:4].hex())
        return result
    file_type = u16(4 if version == 1 else 40)
    result.update(format=f"GEOS {version}.x file", file_type=file_type,
                  file_header_size=header, resource_position_bias=bias,
                  long_name_bytes_hex=b[longname:longname + 36].split(b"\0", 1)[0].hex(),
                  long_name_latin1=b[longname:longname + 36].split(b"\0", 1)[0].decode("latin-1"),
                  file_release=words(file_release, 4), file_protocol=words(file_protocol, 2))
    if file_type != executable_file_type:
        result["limitation"] = "Non-executable GEOS file; no geode tables parsed."
        return result
    geode = header + 24
    imports_start = header + 88
    nr, ni, ne, udata = words(header + 8, 4)
    errors = []
    if (nr, ni, ne) != (u16(geode + 56), u16(geode + 52), u16(geode + 50)):
        errors.append("Inconsistent copied resource/import/export counts")
    if nr > 2000 or ni > 200 or ne > 10000:
        raise ValueError("Implausible table counts")
    imports = []
    for index in range(ni):
        off = imports_start + 14 * index
        imports.append({"index": index, "file_offset": off,
                        "name": b[off:off + 8].decode("ascii").rstrip(),
                        "attributes": u16(off + 8), "protocol": words(off + 10, 2)})
    exports_start = imports_start + ni * 14
    resource_start = exports_start + ne * 4
    sizes = words(resource_start, nr)
    positions = struct.unpack_from(f"<{nr}I", b, resource_start + nr * 2)
    reloc_sizes = words(resource_start + nr * 6, nr)
    flags = words(resource_start + nr * 8, nr)
    end_tables = resource_start + nr * 10
    resources, exports, relocations = [], [], []
    counts, imported = collections.Counter(), collections.Counter()
    for index in range(nr):
        start, size = positions[index] + bias, sizes[index]
        reloc_start = start + ((size + 15) & ~15)
        reloc_end = reloc_start + reloc_sizes[index]
        if start < end_tables or reloc_end > len(b):
            errors.append(f"Resource {index} outside data bounds")
        if reloc_sizes[index] % 4:
            errors.append(f"Resource {index} relocation length not divisible by 4")
        next_start = positions[index + 1] + bias if index + 1 < nr else len(b)
        gap = next_start - reloc_end
        if gap < 0 or (gap > 0 and any(b[reloc_end:next_start])):
            errors.append(f"Resource {index} overlaps next or has nonzero unclassified gap")
        resources.append({"resource": index, "file_offset": start, "size": size,
                          "stored_position": positions[index], "relocation_offset": reloc_start,
                          "relocation_bytes": reloc_sizes[index], "relocation_count": reloc_sizes[index] // 4,
                          "flags": f"0x{flags[index]:04X}", "flag_names": "|".join(v for k, v in FLAGS.items() if flags[index] & k),
                          "zero_gap_after_relocations": gap})
        for n in range(reloc_sizes[index] // 4):
            off = reloc_start + n * 4
            info, extra, target = struct.unpack_from("<BBH", b, off)
            source, kind = info >> 4, info & 15
            if source not in SOURCES or kind not in TYPES or target + 2 > size:
                errors.append(f"Invalid relocation at {off:#x}")
                continue
            val = u16(start + target)
            name = ""
            if source == 1:
                if extra >= ni:
                    errors.append(f"Invalid import index at {off:#x}")
                else:
                    name = imports[extra]["name"]
                    imported[(name, val, TYPES[kind])] += 1
            elif source == 0:
                name = "<kernel>"
                imported[(name, val, TYPES[kind])] += 1
            counts[(SOURCES[source], TYPES[kind])] += 1
            relocations.append({"resource": index, "relocation_index": n, "table_file_offset": off,
                                "info": f"0x{info:02X}", "source": SOURCES[source], "type": TYPES[kind],
                                "extra": extra, "target_resource_offset": target, "target_file_offset": start + target,
                                "unrelocated_word": val, "library": name})
    for ordinal in range(ne):
        off = exports_start + ordinal * 4
        addr, res = words(off, 2)
        if not ((res == 0 and addr == 0) or (res < nr and addr < sizes[res])):
            errors.append(f"Export {ordinal} outside its resource")
        exports.append({"ordinal": ordinal, "table_file_offset": off, "resource": res,
                        "resource_offset": addr, "file_offset": positions[res] + bias + addr if res < nr else None})
    result.update(format=f"GEOS {version}.x geode", permanent_name=b[geode + 20:geode + 28].decode("ascii").rstrip(),
                  permanent_extension=b[geode + 28:geode + 32].decode("ascii").rstrip(),
                  attributes=f"0x{u16(header):04X}", geode_type=u16(header + 2),
                  geode_release=words(geode + 6, 4), geode_protocol=words(geode + 14, 2),
                  kernel_protocol=words(header + 4, 2) if version == 1 else None,
                  resource_count=nr, import_count=ni, export_count=ne, udata_size=udata,
                  library_entry_resource=u16(geode + 46), library_entry_offset=u16(geode + 44),
                  imports=imports, exports=exports, resources=resources,
                  relocation_count=len(relocations), relocations=relocations,
                  imported_ordinals=[{"library": name, "ordinal": ordinal, "type": kind,
                                      "value_meaning": "library_handle_sentinel" if kind == "HANDLE" and ordinal == 0xFFFF else "export_ordinal", "count": count}
                                     for (name, ordinal, kind), count in sorted(imported.items())],
                  relocation_counts=[{"source": source, "type": kind, "count": count} for (source, kind), count in sorted(counts.items())],
                  table_offsets={"imports": imports_start, "exports": exports_start, "resource_sizes": resource_start,
                                 "resource_positions": resource_start + nr * 2, "resource_relocation_sizes": resource_start + nr * 6,
                                 "resource_flags": resource_start + nr * 8, "end": end_tables}, validation_errors=errors)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--output", type=Path, default=Path("pm-backport/native-binary/reports"))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    paths = sorted(p for p in args.root.rglob("*") if p.is_file() and (p.suffix.lower() == ".geo" or p.name.upper() == "KERNEL.EXE")) if args.root.is_dir() else [args.root]
    summaries = []
    for p in paths:
        try:
            r = inspect(p)
        except (ValueError, struct.error, UnicodeDecodeError) as exc:
            r = {"path": str(p), "parse_error": str(exc)}
        rel = str(p.relative_to(args.root)) if args.root.is_dir() else p.name
        if r.get("format", "").endswith("geode") or p.name.upper() == "KERNEL.EXE":
            stem = rel.replace("/", "__").replace(".", "_")
            (args.output / f"{stem}.json").write_text(json.dumps({k:v for k,v in r.items() if k != "relocations"}, indent=2) + "\n")
            for key in ["resources", "exports", "relocations", "imported_ordinals"]:
                csv_out(args.output / f"{stem}-{key}.csv", r.get(key, []))
        summary = {k:v for k,v in r.items() if k not in ["resources", "exports", "relocations", "imported_ordinals"]}
        summaries.append(summary)
    (args.output / "inventory.json").write_text(json.dumps(summaries, indent=2) + "\n")
    csv_out(args.output / "inventory.csv", [{"path":r["path"], "format":r.get("format", "parse error"), "size":r.get("size"), "name":r.get("permanent_name"), "extension":r.get("permanent_extension"), "protocol":".".join(map(str,r.get("geode_protocol",[]))), "kernel_protocol":".".join(map(str,r.get("kernel_protocol") or [])), "resources":r.get("resource_count"), "imports":r.get("import_count"), "exports":r.get("export_count"), "relocations":r.get("relocation_count"), "errors":str(r.get("validation_errors",r.get("parse_error",[])))} for r in summaries])
    print(json.dumps({"files": len(summaries), "formats": dict(collections.Counter(r.get("format", "parse error") for r in summaries)), "geodes_with_errors":sum(bool(r.get("validation_errors") or r.get("parse_error")) for r in summaries), "output":str(args.output)}, indent=2))


if __name__ == "__main__":
    main()

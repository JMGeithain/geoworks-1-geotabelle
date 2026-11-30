# Native trace primitive research

This helper was prepared during Save As failure isolation. A later runtime
retest passed after waiting for the native dialog to become ready before typing.
The helper was not integrated or executed. It is not part of the release.
It passes the available ESP1.x assembler syntax check. The object contains the
literal DOS path bytes `C:\TRACE.BIN` (the backslash is emitted as byte5C to
avoid ESP string-escape processing).

Exact native kernel evidence:

| Operation | Ordinal | Contract / code evidence |
|---|---:|---|
| FileOpen | 34 | DS:DX zero-terminated path, AL access byte; kernel12EC selects DOS AH3D; returns AX handle on CF clear |
| FileCreate | 35 | AH mode, AL access, CX attributes, DS:DX path; returns AX handle on CF clear |
| FilePos | 3C | BX handle, AL origin, CX:DX offset; returns DX:AX position |
| FileWrite | 3B | BX handle, CX bytes, DS:DX source, AL00 for returned error carry |
| FileClose | 36 | BX handle, AL00 for returned error carry |

Create modes are proved from target kernel code1344..1380, independently of
modern headers. Original AH0 opens and truncates an existing file. AH1 opens an
existing file unchanged. AH2 rejects an existing file with error0082. All create
when the open attempt fails with file-not-found0002. The native Save As path
uses access byte92 at MOTIF resource26:1250.

The helper uses FileCreate with AX0192 and CX0, then seeks to end and writes one
record. It closes after each record so the completed write is available after a
later application failure. Failures are ignored without querying UI state. The
helper preserves registers and flags. It requires dgroup bytes0300..031F and
the existing bridge variable names shown in its source; these must be checked
before any future integration. It fixes the debug path to `C:\TRACE.BIN` for
the isolated DOSBox test mount.

Records have magic `GTR1` followed by13 little-endian words:

| Byte offset | Field |
|---:|---|
| 04 | Sequence |
| 06 | Phase supplied in AX |
| 08 | Entry BP |
| 0A | Stored document block handle |
| 0C | Stored document chunk |
| 0E | Cached view window |
| 10 | Current GState |
| 12 | Dirty state |
| 14 | File format |
| 16 | Entry DS |
| 18 | Entry ES |
| 1A | Entry CX |
| 1C | Entry DX |

The helper does not prove which earlier fix resolved the lifecycle issue.
Binding document optrs only in New/Read and restoring ES after FilePos were
changed together; their individual effects were not isolated.

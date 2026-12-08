# GeoTabelle aus dem Quelltext bauen

Der Build entspricht dem von GeoSheet 0.2 (C89-Kern mit Open Watcom C/16,
native Brücke mit Esp/Glue, Objektressourcen aus den GeoWorks-1.2-Vorlagen
BOUNCE.GEO, NOTEPAD.GEO und VIEWER.GEO). Mit unveränderten Quellen erzeugt
diese Toolchain GEOSHEET.GEO 0.2 byte-genau neu; das wurde geprüft.

Umgebung: Linux x86-64 oder WSL (Ubuntu 24.04), Python 3, gcc.

Einmalig einrichten (Pfade relativ zu diesem Ordner):

1. QEMU für die 32-Bit-Werkzeuge:
     sudo apt install qemu-user-static
     mkdir -p pm-backport/toolchain-research
     cp /usr/bin/qemu-i386-static pm-backport/toolchain-research/

2. Open Watcom Snapshot 2020-12-01 (genau dieser, siehe
   spreadsheet/toolchain/watcom-release.json):
     curl -LO https://github.com/open-watcom/open-watcom-v2/releases/download/2020-12-01-Build/ow-snapshot.tar.gz
     W=pm-backport/toolchain-research/watcom; mkdir -p $W spreadsheet/toolchain/watcom286
     tar -xzf ow-snapshot.tar.gz -C $W --wildcards 'binl/wcc' 'binl/wasm' 'binl/wlink' 'binl/wlib' 'binl/*.lnk' 'h/*'
     tar -xzf ow-snapshot.tar.gz -C spreadsheet/toolchain/watcom286 --wildcards 'lib286/*'

3. 32-Bit-Sysroot für Esp/Glue:
     cd /tmp && apt-get download libc6-i386 libc6-dev-i386 lib32gcc-13-dev
     S=<dieser Ordner>/spreadsheet/toolchain/sysroot; mkdir -p $S/lib
     for d in /tmp/*.deb; do dpkg-deb -x $d $S; done
     ln -sfn usr/lib32 $S/lib32; ln -sf ../usr/lib32/ld-linux.so.2 $S/lib/ld-linux.so.2

4. Esp und Glue aus PC/GEOS (Commit caa9b436a7e870ca405c68c0a1ac1091f929f2a1):
     git clone --filter=blob:none --sparse https://github.com/bluewaysw/pcgeos /tmp/pcgeos
     (cd /tmp/pcgeos && git sparse-checkout set Tools && git checkout caa9b436a7e870ca405c68c0a1ac1091f929f2a1)
     cp -a /tmp/pcgeos/Tools spreadsheet/toolchain/source/
     cd spreadsheet/toolchain/source
     find Tools -type f \( -name '*.c' -o -name '*.h' -o -name '*.y' -o -name '*.l' \) -exec sed -i 's/\r$//' {} +
     patch -p1 < ../pcgeos-gcc32.patch
     Zusätzlich (ältere Quellstände, siehe gcc32-source-fixes.patch):
       esp/parse.c:  "{ _asm int 3; ;"      ->  "{ __asm__(\"int $3\"); ;"
       esp/scan.c:   "*yyin = stdin;"       ->  "*yyin = NULL;"
       utils/fileUtil.c: file->_handle -> fileno(file);
                         sys_errlist[errno] -> strerror(errno), Bedingung -> if (1)
     cd ../../..
     python3 spreadsheet/toolchain/build_gcc32.py
     python3 spreadsheet/toolchain/link_gcc32.py

5. Schriftdateien der Vorlage: ROMAN.FNT, SANS.FNT und MONO.FNT aus dem
   FONT-Ordner der GeoWorks-1.2-Installation nach
   pm-backport/target-original/GWSVGA/FONT kopieren (für die Hosttests
   zusätzlich BUDGET.EPS und BALANCE.EPS nach .../GWSVGA/DOCUMENT/QUATTRO).

Bauen (vorher die Vorlagen aus der eigenen Installation einlegen, siehe pm-backport/target-original/README.txt):
     ./build_geotabelle.sh
Ergebnis: spreadsheet/native/GEOTAB.GEO (mit Hosttests).

Deutsche Texte in C-Quellen
---------------------------
Die C-Quellen enthalten nur ASCII; Umlaute stehen als Oktal-Escapes im
GEOS-1.x-Zeichensatz (obere Hälfte wie Mac Roman, z. B. ä = \212,
ö = \232, ü = \237, ß = \247, € = \333). Neue Texte in UTF-8 schreiben und
danach umsetzen:
     python3 spreadsheet/tools/geos_charset.py spreadsheet/app/datei.c
Die Python-Generatoren der Oberfläche kodieren ihre Texte selbst mit
mac_roman.

Geänderte und neue Dateien gegenüber GeoSheet 0.2
-------------------------------------------------
neu:      spreadsheet/app/locale_de.c/.h   deutsche Ein-/Ausgabe (Zahlen,
                                            Formeln, Fehlertexte)
          spreadsheet/native/objects/helptext.py, help_de.txt, info_de.txt,
                                            help_para_elems.hex  echte Hilfefenster
                                            (Verfahren aus GeoZeit)
          spreadsheet/app/test_locale_de.c Tests der deutschen Umsetzung
          spreadsheet/examples/make_beispiel.c, BEISPIEL.GSS
          spreadsheet/tools/geos_charset.py, build_geotabelle.sh
geändert: app.c, app.h, app_edit.c, paint_grid.inc, test_app.c
          chart/chart.c (Dezimalkomma), chart/chart_sheet.c (Titel, Zahlen)
          toolchain/build_core.py (zwei neue Module)
          native/bridge.asm.in (Ende-Taste, Bereichsdialog R3:0210,
                                Zwischenablagename "GeoTabelle-Grafik")
          native/build_bridge.py (Name GeoTabelle, geotabel, Token GTAB,
                                  Version 1.1)
          native/objects/*.py (deutsche Menüs, Knöpfe, Dialoge, Hilfe-Menü,
                               Knopfleiste zweizeilig, Hilfe-Menü mit
                               Hilfe- und Info-Dialog, Ansicht 600 x 330
                               Start-/Mindestgröße, bis 1600 x 1200;
                               ab 1.2 Bildknöpfe aus upstream/freegeos-art
                               und Info-Fenster im Datei-Menü)
neu in 1.2: spreadsheet/app/info_de.c/.h (Texte des Info-Fensters),
            spreadsheet/native/jme_logo.bin (Logo 72 x 72, aus Zeichensatz
            Tabelle, tools/make_logo.py), Info-Behandlung in bridge.asm.in

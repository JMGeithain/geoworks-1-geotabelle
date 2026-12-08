# GeoTabelle für GeoWorks 1

Deutsche und verbesserte Tabellenkalkulation für GeoWorks / Ensemble 1.2
(Kernel 622.3, UI 693.0), hervorgegangen aus dem ersten Versuch **GeoSheet 0.2**.
Rechenkern, Dateiformate und Diagramme stammen aus GeoSheet, die Oberfläche
ist vollständig deutsch und um einige Funktionen erweitert.

![Knopfleiste mit Bildern bei 640 × 480](bilder/01-zweizeilige-knopfleiste-640x480.png)
![Info über GeoTabelle](bilder/03-infofenster.png)
![Hilfefenster](bilder/02-hilfefenster.png)

## Installation

1. GeoWorks sauber beenden.
2. [`release/GEOTAB.GEO`](release/GEOTAB.GEO) in den Ordner `WORLD` kopieren.
3. Bei Bedarf [`release/BEISPIEL.GSS`](release/BEISPIEL.GSS) nach `DOCUMENT` kopieren.
4. GeoWorks starten und im GeoManager **GeoTabelle** öffnen.

GeoTabelle hat ein eigenes Token (`GTAB`) und den Geode-Namen `geotabel`; es
läuft neben einem vorhandenen `GEOSHEET.GEO`.

## Funktionen

- **Deutsche Oberfläche:** Menüs Übertragen, Bearbeiten, Format, Schrift,
  Diagramm und Hilfe, deutsche Knöpfe, Dialoge, Statusmeldungen und
  Fehlertexte (`#WERT!`, `#DIV/0!`, `#BEZUG!`, `#NAME?`, `#ZAHL!`, `#ZIRKEL!`,
  `#GRENZE!`). Das Datei-Menü stammt von GeoWorks selbst.
- **Zweizeilige Knopfleiste mit Bildern:** oben Neu, Öffnen, Sichern, Zelle
  bearbeiten, Löschen, Ausschneiden, Kopieren, Einfügen und Rückgängig mit den
  Bildern aus GeoCalc unter FreeGEOS, darunter die Diagrammknöpfe einschließlich
  eines neu gezeichneten Bildes für gestapelte Säulen.
  Das Fenster startet mit 600 × 330 Punkten Tabellenfläche und passt damit auch
  auf einen 640 × 480-Desktop; es lässt sich bis 1600 × 1200 vergrößern.
- **Deutsche Zahlen:** Dezimalkomma, Tausenderpunkte bei Fest und Währung,
  Euro-Format `1.200,00 €`. Eingaben wie `1,5`, `1.234,5`, `12,5%` oder
  `3,50 EUR` werden erkannt; Prozent- und Euro-Eingaben setzen gleich das Format.
- **Deutsche Formeln** mit Semikolon und Dezimalkomma:
  `=SUMME(B2:B7)`, `=WENN(B2=0;0;D2/B2)`, `=RUNDEN(C3*1,19;2)`.
  Funktionen: SUMME, MITTELWERT, MIN, MAX, ANZAHL, WENN, UND, ODER, NICHT,
  WAHR, FALSCH, ABS, WURZEL, RUNDEN, GANZZAHL, REST, PI. Englische Namen
  (SUM, IF …) werden weiterhin verstanden.
- **Einfügemarke beim Bearbeiten:** Doppelklick oder *Zelle bearbeiten*, dann
  Pfeil links/rechts, Pos1 und Ende; Entf und Rücktaste löschen an der Marke.
  Beim Neueingeben übernehmen auch die Pfeiltasten. Ende springt zur letzten
  benutzten Zelle.
- **Echtes GeoWorks-1-Hilfefenster** wie in GeoZeit: GenTextDisplay mit
  Überschriften, Aufzählungen und Bildlaufleiste, Knöpfe *Seite hoch*,
  *Seite runter*, *Schließen* (auch mit Esc).
- **Info über GeoTabelle** im Datei-Menü, gestaltet wie in den anderen Apps
  (BeispielApp, Zeichensatz Tabelle): zentrierter Text, JME-Logo, OK oder Esc
  schließt.
- **Diagramme:** Säulen, Balken, Linien, Kreis, Fläche, Punkte (XY), gestapelte
  Säulen – mit deutschem Titel und Dezimalkomma.
- **Dateien:** GSS (kompatibel zu GeoSheet), Quattro Pro WQ1 (Öffnen und
  Export), Lotus WK1 und Quattro-EPS-Diagramme (Öffnen). Formeln werden intern
  in englischer Schreibweise gespeichert, damit Dateien austauschbar bleiben.
- **Zwischenablage:** Zellen samt Formeln; zusätzlich als Grafik für GeoWrite
  und GeoDraw.

## Grenzen und Hinweise

- 256 belegte Zellen (A1 bis IV8192), 127 Zeichen je Zelle, Diagramme mit
  höchstens 32 Werten und 3 Reihen.
- Das Euro-Zeichen ist im GEOS-1-Zeichensatz der Code DBh (bisher „¤“). Es
  erscheint als €, sobald die Schriften angepasst sind.
- Im deutschen Formelmodus ist das Komma immer Dezimalzeichen; Argumente mit
  Semikolon trennen.
- Nach einem Klick auf einen Knopf der Knopfleiste einmal in die Tabelle
  klicken, damit die Tasten wieder an die Tabelle gehen.

## Geprüft

- Hosttests: 11.182 Prüfungen der App und 38 des Dateiformats, auch mit
  Address/Undefined Sanitizer, alle bestanden.
- Echter Lauf in GeoWorks Pro 1.2 unter DOSBox mit 800 × 600 und 640 × 480
  (64K-Farben): Eingabe, Formeln, Einfügemarke, Hilfe- und Info-Fenster,
  Sichern/Öffnen, Diagramme, Einfügen in GeoWrite, Bildknöpfe und
  Info-Fenster (Version 1.3 bei 640 × 480); Umlaute beim Import von
  `HAUSHALT.WQ1` aus Quattro Pro.

## Bauen

Siehe [BAUEN.md](BAUEN.md). Kurz: Open Watcom C/16 (Snapshot 2020-12-01),
Esp/Glue aus PC/GEOS, Python 3; die Vorlagen `BOUNCE.GEO`, `NOTEPAD.GEO`,
`VIEWER.GEO` und drei Schriftdateien kommen aus der eigenen
GeoWorks-1.2-Installation und werden nicht mitgeliefert. Dann
`./build_geotabelle.sh`.

## Versionen

- **1.3** (8.12.2026): Drucken über Datei > Drucken (Tabelle, markierter
  Bereich oder Diagramm, auch mehrseitig); Umlaute und ß beim Import/Export von Quattro-WQ1
  (DOS-Zeichensatz 437) und Lotus-WK1 werden richtig umgewandelt; der
  Öffnen- und Import-Dialog beginnt im Ordner GEOWORKS\DOCUMENT; Rückgängig
  belegt nur noch einen Speicherblock (vorher „Speicher voll“ beim Diagramm
  nach einem WQ1-Import).
- **1.2** (8.12.2026): Bildknöpfe wie in GeoCalc, Info-Fenster mit Logo im
  Datei-Menü, Esc schließt das Hilfefenster.
- **1.1** (30.11.2026): zweizeilige Knopfleiste, echtes Hilfefenster.
- **1.0** (30.11.2026): deutsche Fassung von GeoSheet 0.2.

## Lizenz

2026 (c) Johannes Möller, Syhra.
Neu geschriebener Code: MIT-Lizenz ([LICENSE](LICENSE)). Aus GeoCalc
(PC/GEOS, [bluewaysw/pcgeos](https://github.com/bluewaysw/pcgeos)) übernommene
Teile: Apache-Lizenz 2.0, siehe `spreadsheet/upstream/geocalc`.
Knopfbilder aus FreeGEOS (`spreadsheet/upstream/freegeos-art`): Apache-Lizenz 2.0.
JME-Logo: Johannes Möller.
Open-Watcom-Laufzeitteile: Open Watcom Public License.

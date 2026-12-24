# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage (SSStorage)** ist ein minimalistisches Windows-Dienstprogramm zum sicheren Aufteilen von Dateien, zur Komprimierung, optionalen Verschlüsselung und fehlertoleranten Wiederherstellung mittels Reed-Solomon-Codes. Nativ in C++17 und Win32-API statisch gelinkt erstellt, läuft es als einzelne eigenständige ausführbare Datei ohne externe Laufzeitabhängigkeiten und bietet eine übersichtliche monochrome GUI (mit live umschaltbarer Oberfläche für 10 Sprachen:简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский und Español), ein globales Windows-Kontextmenü im 7-Zip-Stil (in der Installer-Edition) sowie eine vollständige Befehlszeilenschnittstelle (CLI).

---

## Hauptfunktionen

- **Durchgängige Sicherheitspipeline**: `Dateien / Ordner → TAR-Archivierung → Komprimierung → optionale Verschlüsselung → CSX-AONT-Transformation (Alles-oder-Nichts) → Cauchy Reed-Solomon K-von-N-Aufteilung über GF(2^8)`
- **Native Komprimierung ohne externe Bibliotheken**: nutzt das in Windows integrierte `cabinet.dll` mit **Standard (MSZIP / DEFLATE)**, **Schnell (XPRESS-Huffman)**, **Maximal (LZMS)** und **Keine (nur TAR)**
- **Flexible Verschlüsselungsmodi**:
  - **Keine**: nur CSX-AONT + Reed-Solomon-Aufteilung
  - **Passwort**: reine C++17-Implementierung von **Argon2id** (geprüft gegen die offiziellen **RFC 9106**-Testvektoren, mit den Profilen Schnell / Standard / Hoch) + hardwarebeschleunigtes **AES-256-GCM** über Windows CNG mit als AAD gebundenen Archiv-Metadaten
  - **Einzelne Schlüsseldatei (`*.ssskey`)**: zufälliger 256-Bit-AES-Schlüssel gebunden an eine 128-Bit-Key-Set-UUID
  - **Schlüssel-Shards (`*.ssskey.001` .. `*.ssskey.064`, 2–64 Teile)**: **Shamir Secret Sharing** über ein unabhängiges $GF(2^8)$-Feld (`0x11B`) mit unabhängig konfigurierbarem Schwellenwert $K_k$-von-$N_k$, separater Schlüsselwiederherstellung und Ordner-Integritätsprüfung
- **Schutz bei einzelnen Shards über 4 GB**: prüft vor dem Schreiben auf Datenträger automatisch die genaue Shard-Größe; überschreitet ein Shard 4 GB, erfolgt eine Sicherheitsabfrage (in der CLI interaktiv oder per `-y / --yes`)
- **Intelligente Erkennung & fehlertolerante Wiederherstellung**:
  - Gruppiert benachbarte `*.sss`-Shards automatisch anhand der 128-Bit-Archiv-UUID, unterstützt mehrere Gruppen und ordnerübergreifende Auswahl, überspringt beschädigte Shards automatisch und prüft SHA-256-Integrität
  - Strikter Zip-Slip-Schutz bei der TAR-Extraktion plus authentifizierte interne SHA-256-Prüfung
- **Zwei Ausgabevarianten (native statische x64- & x86-Builds)**:
  - **Installer (`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)**: installiert standardmäßig nach `C:\Program Files\bg2foa-tools\SecureShardStorage` (32-Bit: `Program Files (x86)\bg2foa-tools\SecureShardStorage`; bei Ordnerauswahl über „Durchsuchen...“ wird automatisch `\bg2foa-tools\SecureShardStorage` angehängt, während eine manuelle Eingabe im Pfadfeld unverändert übernommen wird), bietet einen in 10 Sprachen lokalisierten Installer und Deinstaller, die sich automatisch an die Windows-Systemsprache anpassen (ohne Schaltfläche zum manuellen Sprachwechsel), beendet sich nach Abschluss automatisch, registriert das Windows-Kaskaden-Kontextmenü **`SecureShardStorage`** (für Dateien, Ordner und Ordnerhintergrund mit **Shards erstellen**, **Dateien wiederherstellen starten** und **Schlüssel wiederherstellen starten**, die direkt den jeweiligen Tab öffnen, den gewählten Pfad in Schritt 1 übernehmen und den Ordner automatisch durchsuchen; `.sss`, `.ssskey` und `.ssskey.*` unterstützen zusätzlich Doppelklick und direkte Prüf-/Wiederherstellungsaktionen), **synchronisiert beim Sprachwechsel im installierten Programm alle 10 Kontextmenü-Sprachen still über `HKCU\Software\Classes\...` ohne UAC-Abfrage** (mit sofortiger Aktualisierung des Explorers) und enthält einen standardmäßigen, systemsprachlich lokalisierten Deinstaller (bereinigt HKLM, HKCU und Verknüpfungen)
  - **Portable Version (`SSStorage-x64.exe` / `SSStorage-x86.exe`)**: eigenständige Einzeldatei mit Architekturkennung im Dateinamen ohne Kontextmenü-Registrierung
- **Minimalistische flache GUI, 10 Sprachen & vollständige CLI**: monochrome Win32-Oberfläche (Hochformat 2:3, Drag & Drop, sofortiger Wechsel zwischen Systemsprache, 简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский und Español) sowie CLI-Unterbefehle `split` / `restore` / `verify` / `keygen` / `key-restore`

---

## Funktionsweise & Sicherheitsmodell

Anstatt Dateien lediglich in rohe Stücke zu zerschneiden, verbindet SSStorage **sichere Archivierung, Komprimierung, optionale Verschlüsselung, Alles-oder-Nichts-Transformation (AONT) und Erasure Coding** zu einer durchgängigen Pipeline:

```text
Dateien / Ordner
  --> 1. Sichere TAR-Archivierung --> 2. Native Komprimierung --> 3. Optionale Verschlüsselung
  --> 4. CSX-AONT-Transformation --> 5. Cauchy Reed-Solomon (K-von-N) Aufteilung
```

### 1. Erst packen, dann komprimieren (TAR + `cabinet.dll`)
- **Ein effizienter Datenstrom**: Einzeldateien und verschachtelte Ordner werden zunächst in einen deterministischen TAR-Datenstrom gepackt und anschließend als Ganzes komprimiert, ohne den Kompressionskontext an Shard-Grenzen zu unterbrechen.
- **Manipulations- & Zip-Slip-Schutz**: Vor dem Entpacken prüft SSStorage eine authentifizierte interne SHA-256-Prüfsumme des TAR-Streams und blockiert absolute Pfade sowie `..`-Verzeichniswechsel.

### 2. Schlüssel- & Datenschutz im Überblick
- **Passwort (Argon2id + AES-256-GCM)**: Passwörter werden nie direkt als Schlüssel verwendet; **Argon2id** (RFC-9106-geprüft; Profile Schnell `16 MB, t=2, p=2`, Standard `64 MB, t=3, p=2`, Hoch `256 MB, t=4, p=2`) leitet einen 256-Bit-Schlüssel ab, mit dem **AES-256-GCM** (Windows CNG) die Daten verschlüsselt und Header-Metadaten als **AAD** bindet.
- **Einzelne Schlüsseldatei (`*.ssskey`)**: erzeugt einen 256-Bit-AES-Schlüssel direkt über den System-CSPRNG und bindet ihn an eine 128-Bit-Key-Set-UUID — ideal zur getrennten Aufbewahrung.
- **Schlüssel-Shards (Shamir Secret Sharing, $K_k$-von-$N_k$)**: teilt den 256-Bit-Hauptschlüssel über $GF(2^8)$ (`0x11B`) in bis zu 64 Anteile. Beliebige $\ge K_k$ Anteile rekonstruieren den exakten Schlüssel verlustfrei, während weniger als $K_k$ Anteile informationstheoretisch keinerlei Information über den Schlüssel preisgeben.

### 3. Warum CSX-AONT (Alles-oder-Nichts) vor dem Aufteilen?
- Reine Reed-Solomon-Aufteilung hinterlässt lokale Fragmente der Originaldaten in jedem Shard; ein Angreifer mit einzelnen Shards könnte Header oder Textteile rekonstruieren.
- **CSX-AONT** führt über $GF(2^8)$ eine reversible verkettete Mischtransformation mit SHA-256-Abschlussblock aus. Da jeder Schritt von den vorherigen abhängt, **kollabiert die Rücktransformation bereits bei Fehlen eines einzigen gültigen Shards ($K-1$) vollständig**, sodass unterhalb von $K$ keine nutzbaren Daten extrahiert werden können.

### 4. Cauchy Reed-Solomon $K$-von-$N$ & Fehlertoleranz
- Nach CSX-AONT entstehen $K$ gleich große Blöcke, aus denen eine $K \times N$-**Cauchy-Matrix** über $GF(2^8)$ (`0x11D`) genau $N$ Shards (`.sss.001` .. `.sss.NNN`) erzeugt: die ersten $K$ sind systematische Datenblöcke, die übrigen $N-K$ lineare Paritätsblöcke.
- **Beliebige $K$ Shards stellen alles wieder her**: Solange mindestens $K$ intakte Shards vorliegen, rekonstruiert das lineare Gleichungssystem sämtliche Daten verlustfrei und verkraftet bis zu $N-K$ verlorene oder beschädigte Shards.
- **Automatisches Überspringen beschädigter Shards**: Jeder Shard trägt eine eigene 32-Byte-SHA-256-Prüfsumme am Ende; beschädigte Shards werden automatisch übersprungen, solange mindestens $K$ gültige verbleiben.
- **Platz- und Größenverhältnis** bei einer komprimierten/verschlüsselten Nutzlast von $S$ Bytes:
  - Gesamtspeicher ca. $\frac{N}{K} \cdot S$ (z. B. `3 / 5` ≈ 1,67×, toleriert 2 Verluste; `4 / 7` ≈ 1,75×, toleriert 3 Verluste).
  - Einzelgröße pro Shard ca. $\frac{S}{K} + \text{Header/Trailer}$ — **eine Erhöhung von $K$ verkleinert die einzelnen Shards**, während ein kleineres $K$ die Einzelgröße und den Arbeitsspeicherbedarf bei der Wiederherstellung erhöht.

### 5. Getrennte Schwellenwerte ($K$ für Daten, $K_k$ für Schlüssel)
Bei aktivierten Schlüssel-Shards besitzen Daten und Schlüssel unabhängige Schwellenwerte:
- **Faktortrennung**: Selbst mit $K$ Daten-Shards ist ohne $K_k$ Schlüssel-Shards keine Entschlüsselung möglich, und Schlüssel-Shards allein enthalten keinerlei Nutzerdaten.
- **Zwei Wiederherstellungswege**:
  1. **Schlüssel separat wiederherstellen**: `.ssskey` im Tab **Schlüssel** rekonstruieren (für mehrere Archive wiederverwendbar).
  2. **Wiederherstellung in einem Schritt**: Ordner mit `.ssskey.*`-Shards direkt im Tab **Wiederherst.** angeben — SSStorage stellt den Schlüssel im Arbeitsspeicher wieder her, entschlüsselt das Archiv und speichert die `.ssskey`-Datei automatisch im Ausgabeordner.

---

## Dateiformate

| Dateityp | Erweiterung | Beschreibung |
| :--- | :--- | :--- |
| Daten-Shards | `<name>.sss.001` .. `<name>.sss.255` | 128 B fester Header (Formatversion, 128-Bit-Archiv-UUID, $K/N$, Nonce, KDF-Parameter, UTF-8-Archivname) + RS-Nutzlast + 32 B SHA-256-Trailer |
| Einzelne Schlüsseldatei | `<name>.ssskey` | 64 B fester Header (Key-Set-UUID, Bezeichnung) + 32 B AES-Schlüssel + SHA-256-Prüfsumme |
| Schlüssel-Shards | `<name>.ssskey.001` .. `<name>.ssskey.064` | 64 B fester Header (Key-Set-UUID, $K_k / N_k$ (`2 ~ 64`), Index `share_x`) + 32 B Shamir-Anteil + SHA-256-Prüfsumme |

> **Hinweis**: Die Datenaufteilung nutzt das private $GF(2^8)$-Cauchy-Reed-Solomon-Format (`0x11D`), während CSX-AONT und Shamir Secret Sharing das AES-Polynom (`0x11B`) verwenden. Das Format ist mit keiner Drittanbieter-Software kompatibel. Zum Wiederherstellen müssen beide Schwellenwerte erfüllt sein: $K$ für die Daten und $K_k$ für den Schlüssel.

---

## Projektstruktur

```text
SecureShardStorage/
├── build.ps1                 # Test- und Build-Skript für x64/x86
├── LICENSE                   # Lizenz (GPL-3.0)
├── README.md                 # Dokumentation auf vereinfachtem Chinesisch (Standard)
├── README.zh-TW.md           # Dokumentation auf traditionellem Chinesisch
├── README.en.md              # Dokumentation auf Englisch
├── README.fr.md              # Dokumentation auf Französisch
├── README.de.md              # Dokumentation auf Deutsch
├── README.ja.md              # Dokumentation auf Japanisch
├── README.ko.md              # Dokumentation auf Koreanisch
├── README.pt.md              # Dokumentation auf Portugiesisch
├── README.ru.md              # Dokumentation auf Russisch
├── README.es.md              # Dokumentation auf Spanisch
├── .gitignore                # Git-Ausschlussregeln
├── src/
│   ├── main.cpp              # Einstiegspunkt (GUI / CLI / Installer-Hook)
│   ├── core/                 # Kern & Formate (compress / crypto / gf256 / shard / format / pipeline)
│   ├── gui/                  # Flache Win32-Oberfläche (app / dialogs / i18n / theme)
│   ├── cli/                  # CLI-Unterbefehle (split / restore / verify / keygen / key-restore)
│   ├── shell/                # HKLM/HKCU-Kontextmenü & 10-Sprachen-Sync (nur Installer-Edition)
│   ├── setup/                # Selbstextrahierender Installer, Deinstaller & 10-Sprachen-Texte (setup / setup_i18n / uninstall)
│   ├── tools/                # Installer-Paketpacker (pack_payload)
│   └── res/                  # Symbol, Manifeste & Versionsressourcen (.rc)
├── tests/
│   └── test_core.cpp         # Unit- und End-to-End-Tests
└── build/
    ├── x64/                  # 64-Bit-Builds (SSStorage-x64.exe / SSStorage-Setup-x64.exe)
    └── x86/                  # 32-Bit-Builds (SSStorage-x86.exe / SSStorage-Setup-x86.exe)
```

---

## Kompilierung & Tests

### Voraussetzungen

- Windows 10 / Windows 11
- **LLVM-MinGW (UCRT)**-Toolchain (`x86_64-w64-mingw32-clang++.exe`, `i686-w64-mingw32-clang++.exe`, `windres` und `llvm-readobj`)
  - `MartinStorsjo.LLVM-MinGW.UCRT` per WinGet installieren oder `LLVM_MINGW_BIN` auf den `bin`-Ordner setzen

### Build-Befehle

In PowerShell ausführen:

```powershell
# Alle Unit- und E2E-Tests ausführen sowie x64/x86-Portables und Installer bauen
.\build.ps1

# Schnelle Neukompilierung ohne Tests
.\build.ps1 -SkipTests
```

Die fertigen Dateien liegen unter `build/x64/` und `build/x86/`:
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`: selbstextrahierende Installer (standardmäßig nach `C:\Program Files\bg2foa-tools\SecureShardStorage`; Installer und Deinstaller unterstützen 10 Sprachen automatisch nach Windows-Systemsprache; unterstützen `/S` für stille Installation und `/D=<Pfad>`)
- `SSStorage-x64.exe` / `SSStorage-x86.exe`: portable Einzeldateien ohne Kontextmenü-Registrierung

---

## CLI-Verwendung

```powershell
# Hilfe anzeigen
SSStorage.exe --help

# 1. Datei mit Passwort verschlüsseln und aufteilen (Argon2id + AES-256-GCM)
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# Ordner mit Schlüssel-Shards aufteilen (unabhängig 2-von-3)
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# Bei einem Shard > 4 GB fragt die CLI nach; mit -y / --yes wird ohne Rückfrage fortgefahren
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. Durch automatisches Scannen eines Ordners wiederherstellen
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# Ein-Schritt-Wiederherstellung mit rohen Schlüssel-Shards (.ssskey.*)
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. Shard-Integrität prüfen und gefundene Archivgruppen anzeigen
SSStorage.exe verify "D:\out"

# 4. Eigenständige Schlüsselerzeugung und Wiederherstellung aus Schlüssel-Shards
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. Kontextmenü-Verwaltung & Sprach-Sync (Installer-Edition; --user nur HKCU ohne Adminrechte)
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## Nutzungshinweise

- **Wahl der $K / N$-Vorlage**:
  - Tägliche Sicherungen über mehrere USB-Laufwerke: `3 / 5` (verkraftet 2 Verluste, ~1,67× Größe) oder `4 / 7` (verkraftet 3 Verluste, ~1,75× Größe).
  - Physische Trennung von Daten und Schlüsseln: Schlüssel-Shards aktivieren (z. B. Daten `4 / 7` + Schlüssel `2 / 3`) und an getrennten Orten lagern.
  - Sehr große Dateien (> 4 GB): `10 / 16` oder `20 / 64` wählen, damit einzelne Shards unter dem FAT32-Limit von 4 GiB bleiben und der RAM-Bedarf sinkt.
- **Voraussetzung für Wiederherstellungen**: Der gewählte Ausgabeordner muss bereits vorhanden sein (SSStorage legt fehlende Ordner nicht automatisch an). Beschädigte Shards werden automatisch übersprungen, solange mindestens $K$ intakte Shards verbleiben.
- **Abwärtskompatibilität**: `0.5.1` behält die binäre Formatversion `kFormatVersion = 1` bei und ist vollständig kompatibel mit `.sss`- und `.ssskey`-Dateien aus `v0.1.0`, `v0.2.0`, `v0.2.1`, `v0.2.2`, `0.3.0`, `0.3.1`, `0.3.2`, `0.4.0`, `0.4.1` und `0.5.0`.

---

## Lizenz & Haftungsausschluss

Dieses Projekt ist freie Software unter der **GNU General Public License v3.0 (GPLv3)**. Der vollständige Lizenztext befindet sich in [LICENSE](LICENSE).

- **Erlaubt**: freie Nutzung, Vervielfältigung, Änderung und Weitergabe, auch kommerziell.
- **Erforderlich**: Bei Weitergabe unveränderter oder veränderter Versionen müssen Urheberrechtshinweis und GPLv3-Lizenz erhalten bleiben, der vollständige Quellcode bereitgestellt und abgeleitete Werke ebenfalls unter **GPLv3** veröffentlicht werden.

**Haftungsausschluss**: Diese Software wird „wie besehen“ (AS-IS) ohne ausdrückliche oder stillschweigende Gewährleistungen bereitgestellt. Prüfen Sie die Wiederherstellung stets an Kopien, bevor Sie wichtige Daten damit sichern. Der Autor übernimmt keine Haftung für Datenverluste, verlorene Schlüssel oder Hardwarefehler.

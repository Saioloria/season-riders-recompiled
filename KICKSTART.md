# Star-Stable-Klassiker Recompiled: Kickstart

Statische Recompilation der vier alten Einzelspieler-Spiele *Star Stable* (Autumn, Winter, Spring und Summer Riders, Windows, 2007 bis 2009) zu nativen Programmen. Zuerst Windows, später Linux und macOS.

Owner des Projekts ist Lina. Diese Datei ist für Lina und für die erste Claude-Code-Session im neuen Repo gedacht: Sie sagt, was über die Spiele schon bekannt ist, welche Werkzeuge es gibt, was selbst gebaut werden muss und in welcher Reihenfolge.

Stand: 2026-12-25. Es gibt noch keinen Code und kein Repo. Die vier Discs sind untersucht, die Ergebnisse stehen in Abschnitt 4. Übersetzt, kompiliert oder gestartet wurde noch nichts.

Basis ist [pcrecomp](https://github.com/sp00nznet/pcrecomp) (MIT), Vorbild für Aufbau und Arbeitsweise ist [ReSettlered4](https://github.com/fthomys/ReSettlered4) (GPL-3.0), eine fertige Recompilation von Die Siedler IV.

Nachtrag 2026-12-26: Name, Lizenz, Reihenfolge, Launcher und Übersetzer sind entschieden, sie stehen in `AGENTS.md`. Die Reihenfolge ist jetzt Teil 1 bis 4, die Meilensteine stehen in `docs/roadmap.md`. Wo diese Datei etwas anderes sagt, gilt `AGENTS.md`.

## Inhalt

1. [Entscheidungen](#1-entscheidungen)
2. [Was auf den PC muss](#2-was-auf-den-pc-muss)
3. [So funktioniert das Projekt](#3-so-funktioniert-das-projekt)
4. [Was über die Spiele bekannt ist](#4-was-über-die-spiele-bekannt-ist)
5. [Was pcrecomp mitbringt und was selbst gebaut wird](#5-was-pcrecomp-mitbringt-und-was-selbst-gebaut-wird)
6. [Was man sich bei ReSettlered4 ansieht](#6-was-man-sich-bei-resettlered4-ansieht)
7. [Lizenzen und Rechte](#7-lizenzen-und-rechte)
8. [Einrichten, Schritt für Schritt](#8-einrichten-schritt-für-schritt)
9. [Meilensteine](#9-meilensteine)
10. [Arbeitsweise beim Debuggen](#10-arbeitsweise-beim-debuggen)
11. [Regeln, Git und Stil](#11-regeln-git-und-stil)
12. [Dateien zum Einfügen](#12-dateien-zum-einfügen)
13. [Ideen für später](#13-ideen-für-später)
14. [Risiken und offene Fragen](#14-risiken-und-offene-fragen)
15. [Erster Prompt für die neue Session](#15-erster-prompt-für-die-neue-session)

## 1. Entscheidungen

Alles mit "Vorschlag" entscheidet Lina, am besten vor dem ersten Commit.

| Thema | Entscheidung | Status |
|---|---|---|
| Umfang | alle vier Spiele in einem Projekt, weil sie dieselbe Engine benutzen | Vorschlag, Begründung in Abschnitt 4 |
| Erstes Spiel | Teil 3 (Spring), weil seine EXE auch Teil 4 antreibt | Vorschlag |
| Name | `season-riders-recompiled` | Vorschlag. "Star Stable" ist die Marke eines aktiven Spiels und gehört höchstens in den Untertitel |
| Übersetzer | pcrecomp als Submodul, auf einen Commit festgelegt | fest |
| Erster Weg | 32-Bit-Programm auf Windows, das echte Direct3D 9 und DirectSound benutzt | Vorschlag, der kürzeste Weg zum ersten Bild |
| Zweiter Weg | eigene Schicht für Direct3D 9, dann Linux und macOS | später, Abschnitt 5 |
| Lizenz | GPL-3.0-or-later | Vorschlag, Begründung in Abschnitt 7 |
| Spielkopien | die CD (oder ihr Image) und Kopien mit gepatchter EXE, beide laufen | fest |
| Repo | Claude fragt am Anfang, ob ein privates GitHub-Repo angelegt werden soll. Öffentlich erst nach der Prüfung aus Abschnitt 11 | fest |

## 2. Was auf den PC muss

### Pflicht

| Werkzeug | Wofür | winget-ID |
|---|---|---|
| Windows 10 oder 11, 64 Bit | Entwicklung und Test | |
| Git | Repo und Submodul | `Git.Git` |
| Visual Studio 2022 Community mit "Desktopentwicklung mit C++" | Compiler für **x86** und das Windows SDK. pcrecomps Windows-Host verlangt MSVC x86 | `Microsoft.VisualStudio.2022.Community` |
| CMake ab 3.20 | Build | `Kitware.CMake` |
| Python ab 3.10 | alle Werkzeuge von pcrecomp | `Python.Python.3.13` |
| Python-Pakete `capstone`, `pefile`, `unicorn` | Disassembler, EXE lesen, Übersetzung gegen eine emulierte CPU prüfen | mit `pip`, siehe unten |
| 7-Zip | Images entpacken | `7zip.7zip` |
| `d3dx9_28.dll` (32 Bit) | die Engine lädt sie beim Start. Moderne Windows-Versionen haben sie nicht | `DirectX\DXSETUP.exe` auf der eigenen Spiel-Disc installiert sie |
| Eigene Kopien der Spiele | ohne sie gibt es nichts zu übersetzen | |

Platz: Images und entpackte Daten aller vier Spiele brauchen zusammen etwa 3,5 GB, dazu kommen Visual Studio und der Build.

### Make und MSYS2

Für den Weg über pcrecomp braucht man beides nicht, dort macht CMake die Arbeit. MSYS2 lohnt sich trotzdem, denn damit lässt sich ReSettlered4 selbst bauen und sein Übersetzer ausprobieren.

| Werkzeug | Wofür | Woher |
|---|---|---|
| MSYS2 | Unix-Shell mit GCC und Make unter Windows | winget-ID `MSYS2.MSYS2` |
| Make, GCC, SDL3 | ReSettlered4 bauen | in der **UCRT64**-Shell von MSYS2, Befehl unten |

```
pacman -S --needed make git zip diffutils mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-python
```

MSYS2 hat mehrere Shells mit verschiedenen Compilern. Wenn `gcc` fehlt oder Bibliotheken nicht gefunden werden, ist meistens die falsche offen. Python und CMake gibt es dann auch doppelt, einmal von Windows und einmal von MSYS2: pcrecomp aus der PowerShell benutzen, ReSettlered4 aus UCRT64.

### Nützlich

| Werkzeug | Wofür | winget-ID |
|---|---|---|
| Ghidra 11 oder neuer | Maschinencode lesen, als lesbares C ansehen | keine, [Releases](https://github.com/NationalSecurityAgency/ghidra/releases) |
| JDK 21 | Ghidra braucht es | `EclipseAdoptium.Temurin.21.JDK` |
| x64dbg (darin `x32dbg`) | das Originalspiel anhalten und vergleichen | `x64dbg.x64dbg` |
| [apitrace](https://github.com/apitrace/apitrace) | Direct3D-9-Aufrufe des Originals aufzeichnen und abspielen | keine |
| GitHub CLI | Repo anlegen, Issues, Actions | `GitHub.cli` |
| Ninja | schnellere Builds | `Ninja-build.Ninja` |

### Alles auf einmal installieren

PowerShell:

BITTE JEWEILS VORHER SCHAUEN WAS DRAUF IST!

```powershell
winget install -e --id Git.Git
winget install -e --id Kitware.CMake
winget install -e --id Python.Python.3.13
winget install -e --id 7zip.7zip
winget install -e --id Microsoft.VisualStudio.2022.Community --override "--wait --passive --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended"

# danach ein neues Fenster öffnen
py -3.13 -m pip install capstone pefile unicorn

Capstone C Bitte, auch recompiler in C/C++ programmieren
```

Prüfen:

```powershell
git --version
cmake --version
py -3.13 -c "import capstone, pefile, unicorn; print('ok')"
Test-Path "$env:WINDIR\SysWOW64\d3dx9_28.dll"      # True nach DXSETUP
```

## 3. So funktioniert das Projekt

```
work/                  CD, ISO oder ZIP, so wie man sie hat
   |  entpacken        ZIP, ISO, dann die InstallShield-Archive
   v
orig/<spiel>/          PXStudioEngine.exe, data.csa, Word.pxw, init.txt
   |  analysieren      Funktionen, Sprungtabellen, Importe finden
   |  übersetzen       jede x86-Funktion wird eine C-Funktion
   v
gen/<engine>/*.c
   |  kompilieren      MSVC x86
   v
Programm  =  übersetzter Code  +  runtime/ (unser Code)
   |
   v
Windows: Direct3D 9, D3DX, DirectSound 8, DirectInput 8
```

- Die Spiellogik wird übersetzt, nicht nachprogrammiert und nicht emuliert.
- Der übersetzte Code rechnet mit C-Variablen statt Registern und liest das Abbild der Original-EXE an den Originaladressen.
- Aufrufe über Zeiger (vtables, Callbacks) suchen ihr Ziel in einer Tabelle aller bekannten Funktionen. Fehlt eins, muss das Programm laut anhalten und die Adresse nennen. Sie kommt dann in die Liste der Einstiegspunkte, und die Übersetzung läuft neu.
- Verbesserungen sind Hooks: Unser Code läuft vor einer Spielfunktion oder an ihrer Stelle. Jeder Hook ist abschaltbar.

Der übersetzte Code ist vom Spiel abgeleitet und darf nie veröffentlicht werden. Für Spieler muss die Übersetzung deshalb später auf ihrem eigenen Rechner laufen, aus ihrer eigenen Kopie. Wie man Programm und Spielcode dafür trennt, zeigt [game-library.md von The Found Expedition](https://github.com/fthomys/the-found-expedition/blob/main/docs/architecture/game-library.md).

### Ordner

`work/` ist der Arbeitsordner für alles, was vom Spiel kommt: Die Kopien werden dort unverändert abgelegt, Werkzeuge lesen nur daraus. Er steht in der `.gitignore` und kommt nie ins Repo, genau wie `orig/`, `gen/` und `build/`.

| Ordner | Inhalt | In Git |
|---|---|---|
| `work/` | Arbeitsordner: die eigenen Spielkopien als ZIP, ISO oder entpackt | nein, in `.gitignore` |
| `orig/<spiel>/` | entpackte Spiele | nein |
| `gen/<engine>/` | Analyse und übersetzter Code | nein |
| `build/` | Programme, Logs, Testläufe | nein |
| `config/` | je Spiel und je Engine-Version eine JSON-Datei mit Hashes und Einstiegspunkten | ja |
| `runtime/` | unser Code um das Spiel | ja |
| `tools/` | Python-Werkzeuge: entpacken, übersetzen, testen, nachsehen | ja |
| `pcrecomp/` | Submodul, unverändert | als Submodul |
| `patches/pcrecomp/` | eigene Korrekturen an pcrecomp, falls nötig | ja |
| `docs/` | Aufbau, Entwicklung, Wissen über das Spiel, Roadmap | ja |
| `.claude/memory/` | geteiltes Projektwissen für Claude Code | ja |

## 4. Was über die Spiele bekannt ist

Direkt aus den vier Images gelesen. Vermutungen sind als solche markiert. Adressen sind virtuelle Adressen in der EXE.

### Eine Engine, vier Spiele

Alle vier Spiele bestehen aus `PXStudioEngine.exe` ("Pixel Tales Game Engine") und einem Datenarchiv. Von der EXE gibt es drei Fassungen, Teil 3 und 4 haben dieselbe.

| | Autumn (1) | Winter (2) | Spring (3) | Summer (4) |
|---|---|---|---|---|
| Engine-Version | `2007-12` | `2008-06` | `2008-11` | `2008-11` |
| Gebaut (UTC) | 2007-12-17 17:02 | 2008-06-16 13:57 | 2008-11-24 13:36 | wie Teil 3 |
| Größe der EXE | 1.683.456 | 1.703.936 | 1.703.936 | wie Teil 3 |
| Entry Point | `0x00557FFF` | `0x0055BC0F` | `0x0055BC9F` | wie Teil 3 |
| Dateien in `data.csa` | 8.585 | 10.001 | 10.083 | 10.980 |
| Größe von `data.csa` | 422.407.632 | 540.323.840 | 532.525.568 | 624.470.672 |

Auch die Fassungen untereinander sind sich ähnlich. Ein grober Vergleich hat jede EXE an ihren Aufrufzielen in etwa 3.650 Stücke geteilt und die Adressen ausgeblendet:

| Vergleich | Gleiche Stücke |
|---|---|
| `2007-12` und `2008-06` | 3.174 von 3.614 |
| `2008-06` und `2008-11` | 3.527 von 3.679 |

Was in einer Fassung gefunden wird, lässt sich also meistens automatisch auf die anderen übertragen. Dafür lohnt sich früh ein eigenes Werkzeug `tools/find_same.py`.

### Prüfsummen (sha256)

| Datei | Hash |
|---|---|
| EXE `2007-12`, von der CD | `deac5782695e8afa41c76279d933ff1dbc1270f109baccf318838169fe087640` |
| EXE `2008-06`, von der CD | `3a152c037b7f7c39d9c194d095a5fe592c14ea99443c7cf64b143e5714a782d5` |
| EXE `2008-11`, von der CD | `212192ad0ab3e974058d6758ec3ccb14173fb5a847b4cae77e3dc03c6d29cb24` |
| EXE `2007-12`, gepatcht | `3bf7a020ab0c98233a495b13d552c5c28df26b621971c059c70724a1aae6936e` |
| EXE `2008-06`, gepatcht | `265be90217c3a72daf4a5c59caf5d8aa5a472f9fb45d90c5b2b2cead477bf096` |
| EXE `2008-11`, gepatcht | `08ae768b95243d5f22e2507b659ed1ae0d0854828e602b0b466941d20eaf165e` |
| `data.csa` Autumn | `510bcf2f469dfd242c5636dd778c0342f3caeb4b70eabac76428cf8205b4056b` |
| `data.csa` Winter | `77150999c5eb1dfed4baa150ea51539c2da07b434f68af781c0866e8bd6b286f` |
| `data.csa` Spring | `746d87ff35c4c08da69831e1590923281b696f8ccf4ff346f98cdb65bb5b0891` |
| `data.csa` Summer | `53f95cef64ff24935494eaa9bf9190f992d526ad5cb353f469ef3eca5e1f8913` |

Andere Pressungen haben vielleicht andere Hashes, dann kommt ein Eintrag in `config/` dazu.

### Zwei Formen der EXE, beide müssen laufen

Manche spielen von der CD, andere haben eine Kopie mit gepatchter EXE. Beides wird unterstützt.

| Form | Woher die EXE kommt | CD |
|---|---|---|
| CD | aus dem Installer auf der CD oder im ISO | das Spiel fragt beim Start danach, die CD liegt im Laufwerk oder das ISO ist eingebunden |
| Gepatcht | `PXStudioEngine.exe` liegt lose neben dem ISO | wird nicht gebraucht |

Ein untersuchtes ZIP enthält einen Ordner `Game Files` mit dem ISO und daneben der gepatchten EXE. Die Spieldaten stecken nur im ISO, die lose EXE ersetzt die aus dem Installer.

Die beiden Formen unterscheiden sich je Fassung in genau einem Byte, alles andere ist gleich. Für das Projekt heißt das:

- `config/` kennt je Engine-Version beide Hashes. Analyse, Adressen, Einstiegspunkte und Hooks gelten für beide.
- Übersetzt wird die EXE, die der Spieler hat. Sie verhält sich danach wie vorher: Die CD-Form fragt nach der CD, die gepatchte nicht.
- Eine EXE mit unbekanntem Hash wird abgelehnt, mit einer verständlichen Meldung.
- Getestet wird mit beiden.

### Die EXE

- Visual C++ 7.1 (Visual Studio .NET 2003), 32 Bit, Basis `0x00400000`, keine Relocations. Sie muss also genau an dieser Adresse liegen.
- Die C-Bibliothek ist statisch eingebunden. Die EXE ist weder gepackt noch verschlüsselt, der Code ist direkt lesbar.
- Etwa 490.000 Instruktionen, 3.638 direkt aufgerufene Funktionen in `2007-12` und 3.705 in den beiden anderen, dazu rund 3.800 indirekte Aufrufe.
- Gerechnet wird mit der alten FPU: rund 58.000 x87-Instruktionen. SSE kommt nur etwa 50-mal vor, vermutlich in der C-Bibliothek hinter einer Abfrage mit `cpuid`.

| Section | `2007-12` | `2008-06` und `2008-11` |
|---|---|---|
| `.text` | 0x00401000, 0x16D781 Byte | 0x00401000, 0x171661 und 0x1716E1 Byte |
| `.rdata` | 0x0056F000 | 0x00573000 |
| `.data` | 0x00594000 | 0x00599000 |
| `.rsrc` | 0x005DE000 | 0x005E3000 |

Die Importe, also alles, was die Runtime beantworten muss:

| DLL | Funktionen | Anmerkung |
|---|---|---|
| `KERNEL32` | 99 (in `2007-12`) | Dateien, Speicher, Threads, das meiste aus der C-Bibliothek |
| `USER32` | 25 (in `2007-12`) | ein Fenster, Nachrichten, Maus |
| `d3d9` | 1 | `Direct3DCreate9`, der Rest läuft über COM |
| `d3dx9_28` | 10, ab `2008-06` 15 | siehe unten |
| `DSOUND` | 2 | Ordinal 11 und 12, `DirectSoundCreate8` und vermutlich die Aufnahme |
| `DINPUT8` | 1 | `DirectInput8Create` |
| `comdlg32`, `SHELL32`, `ole32`, `WINMM` | 2, 2, 1, 1 | Dateidialoge des Editors, Speicherort, COM, Uhr |

Die Funktionen aus `d3dx9_28.dll`:

| Gruppe | Funktionen |
|---|---|
| Alle Fassungen | `D3DXMatrixReflect`, `D3DXAssembleShader`, `D3DXComputeBoundingBox`, `D3DXIntersectTri`, `D3DXCreateEffectFromFileA`, `D3DXCreateTexture`, `D3DXCreateTextureFromFileInMemoryEx`, `D3DXCreateTextureFromFileExA`, `D3DXSaveTextureToFileInMemory`, `D3DXSaveTextureToFileA` |
| Neu ab `2008-06` | `D3DXCreateEffect`, `D3DXCreateRenderToSurface`, `D3DXMatrixMultiply`, `D3DXMatrixTranspose`, `D3DXMatrixInverse` |

### Fremde Bibliotheken in der EXE

| Bibliothek | Woran erkannt | Was es nützt |
|---|---|---|
| [ODE](https://www.ode.org/) 0.7, Physik | Pfade der Quelldateien stehen in der EXE | Der Quellcode ist öffentlich. Damit lassen sich Funktionen benennen und ihre Übersetzung prüfen |
| OPCODE, Kollision (Teil von ODE) | Klassennamen | dasselbe |

### Adressen

Stelle des Aufrufs oder der Verwendung, in allen drei Fassungen gesucht. Vor dem Benutzen jede im Listing ansehen.

| Was | `2007-12` | `2008-06` | `2008-11` |
|---|---|---|---|
| `init.txt` wird gelesen | 0x00403C9E | 0x00403C9E | 0x00403C9E |
| `data.csa` wird geöffnet | 0x0040405C | 0x0040405C | 0x0040405C |
| `GetDriveTypeA`, Suche nach der CD | 0x00403884 | 0x00403884 | 0x00403884 |
| `SHGetSpecialFolderPathA`, Speicherort | 0x0040411C | 0x0040411C | 0x0040411C |
| `Word.pxw` wird benutzt | 0x0040E521 | 0x0040E191 | 0x0040E191 |
| `DirectSoundCreate8` | 0x0040FB17 | 0x0040FAE7 | 0x0040FAE7 |
| `Direct3DCreate9` | 0x0041035D | 0x0041032D | 0x0041032D |
| `IDirect3D9::CreateDevice` | 0x0041089F | 0x00410898 | 0x00410898 |
| `DirectInput8Create` | 0x0041259D | 0x004126AC | 0x0041269C |
| `CreateThread`, zwei Stellen | 0x0040FE3E, 0x00417F75 | 0x0040FE0E, 0x004180B5 | 0x0040FE0E, 0x004180A5 |
| Uhr des Spiels, `QueryPerformanceCounter` | 0x0041B30E | 0x0041B43E | 0x0041B42E |
| Uhr des Spiels, Ersatz `timeGetTime` | 0x0041B32B | 0x0041B45B | 0x0041B44B |
| `D3DXAssembleShader`, zwei Stellen | 0x004432A8, 0x004B8C18 | 0x004433E8, 0x004C32E8 | 0x004433D8, 0x004C3378 |
| `D3DXCreateEffect` | gibt es nicht | 0x004E904C | 0x004E90DC |
| Skriptname `CameraAspect` | 0x0043E142 | 0x0043E262 | 0x0043E252 |
| Skriptname `WorldPhysicsGravity` | 0x004DAF62 | 0x004DC5E2 | 0x004DC672 |

Daten: Der Zeiger auf das Direct3D-Gerät liegt bei 0x005D6760 (`2007-12`) und 0x005DB760 (die anderen), die `D3DPRESENT_PARAMETERS` bei 0x005B496C und 0x005B996C.

### Grafik, Ton und Zeit

- Beim Start stehen 800x600 fest im Code (bei 0x0040409D in `2008-11`). Ob das Spiel andere Auflösungen anbietet, ist offen.
- Die Engine fragt den Hersteller der Grafikkarte ab und verzweigt bei NVIDIA (`0x10DE`) und ATI (`0x1002`), ab 0x004103E6 in `2008-11`. Auf heutigen Karten kann das in alte Sonderwege führen.
- Als Text stehen vier Pixel-Shader in der EXE, dreimal `ps_1_1` und einmal `ps_2_0`, dazu kein einziger Vertex-Shader. Die Engine benutzt also vermutlich die feste Vertex-Pipeline von Direct3D 9.
- Die Float-Zahl 1/60 kommt an drei Stellen vor (0x004D90A3, 0x004DB426 und 0x0057DECC in `2008-11`), nahe bei den Namen der Physik-Einstellungen. Es heißt, das Original laufe auf modernen Rechnern besser mit einer Begrenzung auf 60 Bilder pro Sekunde. Beides zusammen spricht dafür, dass die Zeitmessung bei hohen Bildraten Probleme macht. Bewiesen ist das nicht.
- 3/4 als Float steht mehrfach in der EXE, 4/3 gar nicht. Fürs Breitbild zuerst dort und bei `CameraAspect` suchen.
- Der Ton besteht aus WAV-Dateien mit 44,1 kHz: Teil 1 komplett MS-ADPCM, ab Teil 2 auch einzelne unkomprimierte.

### Auf der Disc

Der Installer ist InstallShield 11.5. Die Spieldaten stecken in `data1.cab`, `data2.cab` und `data1.hdr`. Das sind InstallShield-Archive (Kennung `ISc(`), keine normalen CAB-Dateien, deshalb öffnet 7-Zip sie nicht. Aufbau, so geprüft: Alle Dateien ließen sich danach entpacken, jede MD5-Summe stimmte.

| Wo | Was |
|---|---|
| `data1.hdr` + 0x0C | Lage des Verzeichnisses `D` |
| `D` + 0x0C, 0x28, 0x2C | Lage der Dateitabelle `T` (relativ zu `D`), Anzahl der Dateien, Lage der Einträge (relativ zu `T`) |
| Eintrag, 0x57 Byte | Flags (u16), Größe, gepackte Größe und Lage (u32 bei +2, +10, +18), MD5 bei +26, Lage des Namens bei +58, Nummer der CAB-Datei bei +85 |
| Gepackte Daten | Blöcke aus Länge (u16) und rohem Deflate |

`Word.pxw` (die Texte) und `Help.mht` liegen mehrfach unter demselben Namen in den Archiven, eine je Sprache: Englisch, Deutsch, Schwedisch, Norwegisch, Finnisch, Tschechisch, Ungarisch. Wer alles in einen Ordner entpackt, behält nur die letzte. Das Entpacken muss sie also trennen, und eine Sprachauswahl für alle sieben Sprachen ergibt sich daraus fast von selbst.

### Das Archiv `data.csa`

Weder gepackt noch verschlüsselt, alle Zahlen Little Endian:

| Lage | Inhalt |
|---|---|
| 0x00 | Kennung `GEEK` |
| 0x04 | 0x100, vermutlich die Version |
| 0x08 | Beginn der Daten |
| 0x0C | 0x100000, Bedeutung unbekannt |
| 0x10 | Anzahl der Dateien |
| ab 0x14 | je Datei 0x88 Byte: Lage (u32), Größe (u32), Name (128 Byte, beginnt mit `Data\`) |

| Endung | Anzahl in Teil 1 | Inhalt, vermutet nach Name und Aufbau |
|---|---|---|
| `.pte` | 5.822 | Texturen |
| `.pmt` | 1.039 | Materialien |
| `.pme` | 521 | Modelle |
| `.pso` | 390 | Verweise auf Töne |
| `.wav` | 388 | Töne |
| `.pan` | 194 | Animationen |
| `.psm` | 102 | bewegte Modelle |
| `.pxo` | 87 | Szenen, Objekte und Skripte |
| `.pco` | 30 | Kollision |
| `.pfo` | 7 | Schriften |
| `.ter`, `.tei` | je 1 | Gelände |
| `.pxw` | 1 | Texte |

Über 99 % der Dateinamen aus Teil 1 gibt es auch in den anderen Teilen, rund 93 bis 95 % aller Dateien sogar mit gleichem Inhalt.

### Skripte im Klartext

In den `.pxo`-Dateien steht der Quelltext der Spielskripte. Er wird erst im Spiel ausgewertet. Die Sprache spricht Objekte über Pfade an (`parent/...`, `global/...`, `/...`, `this`), ruft Methoden auf und kennt `if` und `else`. Die Namen der eingebauten Befehle stehen in der EXE, zum Beispiel `RunScript`, `StartPhysics` oder `CameraAspect`.

Das hilft an drei Stellen:

- **Verstehen:** Quests, Menüs und Rennen lassen sich lesen, ohne Maschinencode anzusehen.
- **Benennen:** Jeder Befehlsname führt zu der Stelle in der EXE, die ihn kennt, und von dort vermutlich zur passenden Funktion.
- **Testen:** In den Archiven liegen noch Szenen der Entwickler, etwa `DebugScene.pxo`, `DebugPlayer.pxo`, `DebugHorseA.pxo` und `TestHorse.pxo`. Damit ließen sich Teile des Spiels einzeln starten. Der Startpunkt der Engine ist `Global.pxo`.

### Spielstände

Die EXE fragt nach `%LOCALAPPDATA%` (CSIDL 0x1C) und legt darunter einen Ordner an, vermutlich mit dem Namen aus `init.txt`, darin `SaveGame\` mit `.sav`-Dateien.

## 5. Was pcrecomp mitbringt und was selbst gebaut wird

pcrecomp sammelt Werkzeuge und Laufzeitcode aus vielen Recompilations von PC-Spielen. Nah an Star Stable ist [The Movies](https://github.com/sp00nznet/themovies) (2005, MSVC, Direct3D 9): Es läuft laut Projekt bis ins Spiel.

pcrecomp hat keine Releases. Untersucht wurde Commit `c5ef9775e773f1d6f1c198b97770a3e5230dfa51` vom 2026-12-25, darauf das Submodul festlegen. An den Star-Stable-EXEs wurde pcrecomp noch nicht ausprobiert, das ist Meilenstein M1.

### Aus pcrecomp

| Aufgabe | Teil | Hinweis |
|---|---|---|
| InstallShield entpacken | `tools/assets/isextract.py` | kann laut Doku Version 6 und neuer. Mit den Hashes aus Abschnitt 4 prüfen. Klappt es nicht, reicht ein eigenes Skript nach der Tabelle dort |
| EXE ansehen | `tools/pe/pe_analyze.py`, `extract_imports.py` | |
| Funktionen finden | `tools/disasm/disasm32.py`, `tools/lift/recover.py`, `tools/cpp/vtable_scan.py` | |
| Bibliotheken erkennen | `tools/pe/debug_symbols.py` | wertet die ODE-Pfade aus |
| Übersetzen | `tools/lift/lift32.py` über `python -m tools` | für mehr Kontrolle ein eigenes `run_lift.py`, so empfiehlt es pcrecomp |
| Übersetzung prüfen | `tools/lift/difftest.py --pe` | vergleicht Funktionen mit einer emulierten x86-CPU |
| Unter Windows ausführen | `runtime/native32`, `runtime/recomp32` | reicht Importe und COM an das echte Windows weiter |
| Eingaben aufzeichnen und abspielen | `runtime/replay` | für wiederholbare Tests |
| Vor dem Veröffentlichen prüfen | `tools/audit_repo.py` | findet Spieldateien und übersetzten Code, auch in der Historie |

Lesen, in dieser Reihenfolge: [README](https://github.com/sp00nznet/pcrecomp/blob/main/README.md), [docs/PIPELINE.md](https://github.com/sp00nznet/pcrecomp/blob/main/docs/PIPELINE.md), [docs/PUBLISHING.md](https://github.com/sp00nznet/pcrecomp/blob/main/docs/PUBLISHING.md).

### Selbst bauen, für Windows

| Baustein | Aufgabe |
|---|---|
| `tools/unpack.py` | von `work/` bis `orig/<spiel>/`: nimmt ZIP, ISO, CD-Laufwerk oder einen entpackten Ordner, erkennt Spiel und EXE-Form am Hash, trennt die Sprachen. Liegt eine gepatchte EXE neben dem ISO, bleiben beide erhalten: `PXStudioEngine.exe` und `PXStudioEngine.patched.exe` |
| `tools/csa.py` | `data.csa` auflisten und lesen, nur für die eigene Analyse |
| `tools/find_same.py` | eine Adresse aus einer Engine-Fassung in den anderen finden |
| `run_lift.py` | alle drei Fassungen übersetzen, mit ihren Einstiegspunkten aus `config/` |
| Start des Programms | Spielordner wählen, Benutzerordner, Log, Absturzbericht, Testmodus |
| Hooks | Fenster und Auflösung, Seitenverhältnis, Bildrate, Herstellerabfrage der Grafikkarte |
| Testlauf | Spiel starten, nach fester Zeit Bilder und Log ablegen, beenden |
| Launcher und Pakete | ab M7 |

### Selbst bauen, für Linux und macOS

pcrecomps `runtime/win32hle` beantwortet Windows-Aufrufe ohne Windows, hört bei Grafik aber mit DirectDraw 2 auf. Für Direct3D 9 gibt es dort nichts. Drei Lücken bleiben:

| Lücke | Möglichkeiten |
|---|---|
| Direct3D 9 | [DXVK](https://github.com/doitsujin/dxvk) als native Bibliothek einbinden (übersetzt nach Vulkan), oder eine eigene Schicht auf SDL3 GPU wie bei ReSettlered4. DXVK zuerst prüfen, das spart am meisten |
| D3DX | die 10 bis 15 benutzten Funktionen selbst schreiben. Alternative: `d3dx9_28.dll` von der Disc des Spielers mitübersetzen, wie ReSettlered4 es mit Miles und Bink macht. Die DLL ist aber größer als das Spiel selbst (rund 766.000 Instruktionen) und voller MMX, SSE und 3DNow! |
| DirectSound 8, DirectInput 8 | mit SDL3 nachbauen, `win32hle` als Ausgangspunkt |

Der 32-Bit-Weg endet auf macOS, dort laufen nur 64-Bit-Programme. Spätestens dann muss der übersetzte Code als 64-Bit-Programm laufen. ReSettlered4 zeigt, wie das geht: Der Gastspeicher ist ein eigener Block, und jede Adresse wird darauf umgerechnet.

## 6. Was man sich bei ReSettlered4 ansieht

[ReSettlered4](https://github.com/fthomys/ReSettlered4) hat einen eigenen Übersetzer in C und eine eigene Windows-Schicht. Es läuft als 64-Bit-Programm auf Windows, Linux, macOS und Android. Einiges davon löst Probleme, die hier noch kommen:

| Thema | Wo |
|---|---|
| Aufbau von Übersetzer und Runtime | [docs/architecture.md](https://github.com/fthomys/ReSettlered4/blob/main/docs/architecture.md) |
| EXE ohne Relocations: Wie man Funktionen findet, ohne Daten für Code zu halten | dort, Abschnitt "The recompiler" |
| Windows-Schicht: Fenster, Dateien, COM, DirectSound | [runtime/win32/](https://github.com/fthomys/ReSettlered4/tree/main/runtime/win32) |
| Moderne Auflösungen in einem alten Spiel | [docs/graphics.md](https://github.com/fthomys/ReSettlered4/blob/main/docs/graphics.md) |
| Launcher, Pakete, CI | [docs/launcher.md](https://github.com/fthomys/ReSettlered4/blob/main/docs/launcher.md) |
| Notizen über ein Spiel führen | [docs/game-notes.md](https://github.com/fthomys/ReSettlered4/blob/main/docs/game-notes.md) |
| Roadmap als Checkliste | [docs/roadmap.md](https://github.com/fthomys/ReSettlered4/blob/main/docs/roadmap.md) |
| Rechtliche Seiten | [LEGAL.md](https://github.com/fthomys/ReSettlered4/blob/main/LEGAL.md), [CREDITS.md](https://github.com/fthomys/ReSettlered4/blob/main/CREDITS.md), [PRIVACY.md](https://github.com/fthomys/ReSettlered4/blob/main/PRIVACY.md) |

Zwei Unterschiede, falls sein Übersetzer hier ausprobiert werden soll: Er ist auf Visual C++ 6.0 abgestimmt, Star Stable kommt von Version 7.1. Und er kennt kein SSE, seine Windows-Schicht kein Direct3D 9.

## 7. Lizenzen und Rechte

### Code von anderen

| Quelle | Lizenz | Übernehmen | Pflicht |
|---|---|---|---|
| [pcrecomp](https://github.com/sp00nznet/pcrecomp) | MIT | ja, auch verändert | Copyright-Zeile und Lizenztext bleiben dabei, im Repo und in jedem Paket. Für die Teile aus `NOTICE` (zlib, BSD-3-Clause) gelten deren Texte |
| [ReSettlered4](https://github.com/fthomys/ReSettlered4) und [The Found Expedition](https://github.com/fthomys/the-found-expedition) | GPL-3.0 | ja, wenn dieses Projekt auch unter der GPL-3.0 steht | Copyright-Hinweise behalten, Änderungen kennzeichnen, zu jedem Programm den Quellcode anbieten |
| [The Movies](https://github.com/sp00nznet/themovies) | GitHub erkennt keine Standardlizenz | erst die Lizenz im Repo lesen | |
| ODE und OPCODE | in den Quellen von ODE 0.7 nachsehen | zum Vergleichen lesen. Übernehmen erst nach Prüfung | |
| capstone | BSD-3-Clause | als Bibliothek | Lizenztext, falls mitgeliefert |
| unicorn | GPL-2.0 | nur als Testwerkzeug, nie mitliefern | |

Ideen, Aufbau und Arbeitsweise darf man sich überall abschauen. Die Lizenz greift, sobald Code oder Text kopiert wird.

Empfehlung: GPL-3.0-or-later von Anfang an. MIT-Code darf in ein GPL-Projekt, umgekehrt geht es nicht. Mit MIT als eigener Lizenz wäre pcrecomp weiter benutzbar, aus ReSettlered4 dürfte dann aber keine Zeile kommen.

Jede Übernahme steht im selben Commit in `CREDITS.md`: Projekt, Link, Commit, Lizenz, welche Dateien.

### Das Spiel

- Die Rechte an Star Stable liegen nach einem [Interview mit dem damaligen CEO](https://www.dfcint.com/?p=14770) bei Star Stable Entertainment AB, dem Unternehmen hinter Star Stable Online. Die Marke ist also in Benutzung. Eigener Name, eigenes Icon, keine Logos, keine Bilder aus dem Spiel, und im README der Satz, dass es ein inoffizielles Fanprojekt ist.
- Jeder Spieler braucht eine eigene Kopie. Das Projekt verteilt keine, verlinkt keine und hilft nicht beim Suchen.
- Unterstützt wird, was der Spieler schon hat: CD, ISO oder eine Kopie mit gepatchter EXE. Das Projekt erkennt beide EXE-Formen, verteilt aber selbst keine EXE, keinen Patch und keine Anleitung dafür.
- `d3dx9_28.dll` gehört Microsoft und kommt nicht ins Repo. Sie kommt über `DXSETUP.exe` von der Disc.
- Übersetzter Code ist ein abgeleitetes Werk des Spiels und bleibt auf dem eigenen Rechner.

## 8. Einrichten, Schritt für Schritt

PowerShell, in einem Ordner ohne Leerzeichen und Umlaute im Pfad.

**1. Repo anlegen.** `.gitignore` aus Abschnitt 12 kommt in den allerersten Commit, bevor irgendeine Spieldatei im Ordner liegt.

```powershell
mkdir season-riders-recompiled; cd season-riders-recompiled
git init -b main
# .gitignore aus Abschnitt 12 anlegen
git add .gitignore; git commit -m "Add gitignore"

mkdir work     # Arbeitsordner für die Spielkopien, steht in .gitignore

git submodule add https://github.com/sp00nznet/pcrecomp.git
git -C pcrecomp checkout c5ef9775e773f1d6f1c198b97770a3e5230dfa51
git add pcrecomp; git commit -m "Add pcrecomp"
```

Nur wenn Lina ein GitHub-Repo möchte, und dann privat:

```powershell
gh auth login      # einmalig
gh repo create season-riders-recompiled --private --source . --push
```

**2. Spiele entpacken.** Die eigenen Kopien nach `work/` legen, als ZIP, als ISO oder schon entpackt. ZIP und ISO öffnet 7-Zip, danach kommen die InstallShield-Archive nach `orig/autumn`, `orig/winter`, `orig/spring` und `orig/summer`. Eine gepatchte EXE kommt als `PXStudioEngine.patched.exe` daneben, sie überschreibt die von der CD nicht. Danach die Hashes vergleichen:

```powershell
Get-FileHash orig\*\PXStudioEngine*.exe, orig\*\data.csa | Format-Table Hash, Path
git check-ignore work orig      # muss beide Namen ausgeben
git status --short              # darf nichts aus work/ oder orig/ zeigen
```

**3. Das Original einmal spielen.** Installieren und Teil 3 bis ins Spiel bringen, von der CD oder mit der gepatchten EXE. Notieren: Welche Auflösungen gibt es, wo landen die Spielstände, wie sehen Start, Menü und die ersten Minuten aus. Das ist später der Maßstab.

**4. Projektdateien.** `CLAUDE.md` und die Konfigurationen aus Abschnitt 12, `LICENSE`, `README.md`, `LEGAL.md`, `CREDITS.md`, und `docs/` mit Abschnitt 4 als erster Notizseite und Abschnitt 9 als Roadmap.

**5. Erster Versuch.** Die Aufrufe stehen im README von pcrecomp und sind hier noch nicht getestet:

```powershell
cd pcrecomp
py -3.13 tools\pe\pe_analyze.py ..\orig\spring\PXStudioEngine.exe --json ..\gen\2008-11\analysis.json
py -3.13 -m tools ..\orig\spring\PXStudioEngine.exe --all --output ..\gen\2008-11\src
```

## 9. Meilensteine

Bis M5 nur mit der Fassung `2008-11`, also Teil 3 und 4. Danach kommen die beiden anderen dazu.

| | Ziel | Fertig, wenn |
|---|---|---|
| M0 | Gerüst | Repo, Submodul, Entpacken aus `work/` mit geprüften Hashes für beide EXE-Formen, leeres Programm baut als x86 |
| M1 | Übersetzen | die ganze EXE wird zu C, das C kompiliert, jede nicht übersetzte Instruktion ist bekannt und erklärt |
| M2 | Start, mit beiden EXE-Formen | C-Bibliothek und `WinMain` laufen, `init.txt` und `data.csa` werden geöffnet, das Fenster ist da |
| M3 | Erstes Bild | Direct3D-Gerät steht, das Menü ist zu sehen |
| M4 | Bedienbar | Maus, Tastatur, Ton, neues Spiel startet |
| M5 | Spielbar | Reiten, Quests, Rennen, Speichern und Laden, ein Vergleich mit dem Original zeigt keine Unterschiede in der Physik |
| M6 | Alle vier | `2008-06` und `2007-12` laufen genauso, alle sieben Sprachen |
| M7 | Für Spieler | Launcher, Übersetzen auf dem Rechner des Spielers, Pakete, CI |
| M8 | Besser als früher | Abschnitt 13, jede Verbesserung abschaltbar |
| M9 | Linux und macOS | eigene Schicht für Direct3D 9, 64-Bit-Programm |

## 10. Arbeitsweise beim Debuggen

1. Kurzer Testlauf mit Log und Bildern.
2. Das Log vom Anfang lesen, bis zur ersten Auffälligkeit. Spätere sind oft Folgen.
3. Die Stelle in Ghidra oder im Listing ansehen und verstehen, bevor etwas geändert wird.
4. Im Zweifel das Original an derselben Adresse mit `x32dbg` anhalten und die Werte vergleichen.
5. Beheben, die Erkenntnis in die Notizen schreiben, dieselbe Stelle in den anderen Fassungen suchen, committen.

| Was man sieht | Was es meistens ist |
|---|---|
| Aufruf einer unbekannten Adresse | Die Analyse hat eine Funktion übersehen. Adresse in die Einstiegspunkte, neu übersetzen |
| Absturz tief im Spielcode | falsche Übersetzung einer Instruktion davor. Die Funktion mit `difftest.py --pe` prüfen |
| Pferd oder Kamera zittert, fällt durch den Boden, läuft anders | Rundung oder Zeitschritt, siehe Abschnitt 14 |
| Schwarzes Bild, sonst alles normal | Direct3D-Aufrufe mit apitrace aufzeichnen und mit dem Original vergleichen |
| Es passiert nichts mehr | Ein Thread wartet. Herausfinden, worauf |

Aus den anderen Projekten gelernt:

- Ein Stub, der nur ein Warten beendet, versteckt den Fehler.
- Nur als Einstiegspunkt eintragen, was ein Lauf wirklich aufgerufen hat oder was im Listing klar eine Funktion ist. Als Code gelesene Daten zerschneiden echte Funktionen.
- Nicht testen, während ein Build läuft.

## 11. Regeln, Git und Stil

### Ohne Ausnahme

- Nichts vom Spiel ins Repo und nichts daraus Erzeugtes: `work/`, `orig/`, `gen/`, `build/`, keine Skripte aus den `.pxo`-Dateien, keine Bilder, Töne oder Aufnahmen. Vor jedem Commit `git status`.
- Übersetzten oder dekompilierten Code auch nicht in Issues, Chats oder Gists. Mit eigenen Worten beschreiben, Adressen und Namen sind in Ordnung.
- Nichts aus Leaks.
- Bevor das Repo öffentlich wird: `python pcrecomp/tools/audit_repo.py .` laufen lassen. Es prüft auch die Historie.

### Technik

- Erst das Original, dann Verbesserungen.
- Nie eine Adresse raten. Finden, aufschreiben, dann benutzen, mit der Engine-Fassung dabei.
- Was von einer Fassung abhängt, steht in `config/`, nicht im gemeinsamen Code.
- Fehlendes meldet sich laut mit Name und Adresse.
- Tests benutzen einen eigenen Benutzerordner, nie echte Spielstände.
- `pcrecomp/` nicht direkt ändern. Korrekturen kommen als Patch nach `patches/pcrecomp/`. Fehler dort kann Lina als Issue oder Pull Request melden, natürlich ohne Spielcode.

### Git

- Kleine Commits, ein Thema, kurze Nachricht.
- Docs ändern sich im selben Commit wie das, was sie beschreiben.
- Pushen, Releases und Öffentlichmachen nur, wenn Lina es sagt.

## 12. Dateien zum Einfügen

### `.gitignore`

```gitignore
# The games: never committed, every player supplies their own copy.
# work/ is the working folder for the copies (ZIP, ISO, unpacked).
/work/
/orig/
*.zip
*.iso
*.cab
*.hdr
*.csa
*.pxw
*.pxo
*.sav
PXStudioEngine*

# Everything generated from the games (derived from copyrighted code)
/gen/
/build*/
/dist/

# Logs, traces, screenshots and recordings show or contain the games
*.log
*.trace
*.dmp
*.bmp
*.wav
/*.png

# Compiler output
*.obj
*.lib
*.exe
*.dll
*.pdb
*.ilk
*.exp

# Local tooling
/.venv/
/.vs/
/.vscode/
/.idea/
*.gpr
*.rep/
__pycache__/
/CMakeUserPresets.json
/.claude/settings.local.json
Thumbs.db
.DS_Store
```

### `config/engine-2008-11.json`

Für die beiden anderen Fassungen genauso, mit den Werten aus Abschnitt 4.

```json
{
  "exe_sha256": {
    "cd": "212192ad0ab3e974058d6758ec3ccb14173fb5a847b4cae77e3dc03c6d29cb24",
    "patched": "08ae768b95243d5f22e2507b659ed1ae0d0854828e602b0b466941d20eaf165e"
  },
  "built": "2008-11-24T13:36:40Z",
  "image_base": "0x00400000",
  "entry_point": "0x0055BC9F",
  "extra_entries": []
}
```

### `config/spring.json`

```json
{
  "title": "Spring Riders",
  "engine": "engine-2008-11",
  "data_sha256": "746d87ff35c4c08da69831e1590923281b696f8ccf4ff346f98cdb65bb5b0891",
  "languages": ["en", "de", "sv", "no", "fi", "cs", "hu"]
}
```

### `CLAUDE.md`

```markdown
# Season Riders Recompiled

Static recompilation of the four single-player Star Stable games (Autumn,
Winter, Spring, Summer; Windows, 2007 to 2009). All four run on the same
engine, `PXStudioEngine.exe` (x86, Visual C++ 7.1, Direct3D 9), in three
builds: `2007-12` (Autumn), `2008-06` (Winter), `2008-11` (Spring and
Summer). The machine code is translated to C with pcrecomp and linked with
our own runtime.

@.claude/memory/MEMORY.md

## Rules

- The game's code is recompiled, not rewritten and not emulated.
- Never commit the games or anything made from them: `work/`, `orig/`,
  `gen/`, `build/`, no scripts out of `.pxo` files, no assets, no
  screenshots, no recordings. Check `git status` before every commit.
- Never paste translated or decompiled game code into issues, docs or
  comments. Describe it in your own words. Addresses and names are fine.
- `work/` is the working folder for the owner's copies (ZIP, ISO, unpacked).
  It is in `.gitignore`. Tools only read from it.
- Both forms of the executable have to run: the one from the CD, which asks
  for the disc, and the patched one, which does not. They differ in one byte,
  `config/` has both hashes, and everything else is shared. Never ship an
  executable or a patch.
- The original behaviour comes first and stays available. Improvements are
  switchable.
- Never guess an address or a structure: find it in the binary, write it into
  `docs/game-notes/`, then use it. Say which engine build an address is from.
- What depends on a build goes into `config/`, never into the shared runtime.
- Do not edit `pcrecomp/`: it is a submodule. A fix gets a patch in
  `patches/pcrecomp/` with the reason at its top.
- Missing code must be loud: stop with the name and the address.
- Tests use a scratch user folder, never real saved games.
- Say what was tested and what was not.

## Third-party code

- Copy code only under a licence that fits GPL-3.0-or-later. Record project,
  link, commit, licence and files in `CREDITS.md` in the same commit.
- pcrecomp is MIT: its copyright line and licence text stay with every copy
  and go into every package.
- unicorn is GPL-2.0 and used for tests only. Never ship it.

## Commits

- Small commits, one topic, one short line.
- Docs change in the same commit as what they describe.
- Push, tag, release or publish only when the owner says so.

## Docs

- Everything in the repository is in English. Answer the owner in the
  language they write in.
- A page describes how things are now. Every fact lives on one page.
- `docs/roadmap.md` is the checklist of milestones.
- `docs/game-notes/` holds what is known about the games and needed again.
```

### `.claude/memory/MEMORY.md`

```markdown
- [Project overview](project-overview.md): what this is and what the owner has decided
```

### `.claude/memory/project-overview.md`

```markdown
---
name: project-overview
description: What Season Riders Recompiled is, and the owner's decisions with their reasons
metadata:
  type: project
---

A static recompilation of the four single-player Star Stable games, built on
pcrecomp. The state is in `docs/roadmap.md` and `docs/game-notes/`.

- One project for all four games, because they share one engine.
- Spring first: its executable also runs Summer.
- First a 32-bit Windows program on the real Direct3D 9, then our own layer
  for Linux and macOS.
- "Star Stable" appears only in the subtitle, since it is an active trademark.

**How to apply:** product questions (names, defaults, what becomes a setting)
are the owner's. Ask them with a recommendation.
```

Die Entscheidungen hier erst eintragen, wenn Lina sie bestätigt hat.

## 13. Ideen für später

Nichts davon vor M5.

| Idee | Ansatz |
|---|---|
| Moderne Auflösungen und Breitbild | `D3DPRESENT_PARAMETERS` vor `CreateDevice` ändern, Seitenverhältnis über `CameraAspect` und die Fundstellen von 3/4, Menüs und Anzeige getrennt behandeln |
| Fenster und randloses Vollbild | dieselbe Stelle |
| Hohe Bildraten | erst klären, wie Physik und Animation ihre Zeit messen. Danach Physik mit festem Schritt, Bild dazwischen interpoliert |
| Kantenglättung, anisotrope Filterung, weitere Sicht | Zustände beim Zeichnen ändern, Werte aus der Kamera |
| Controller | über SDL3 oder XInput, auf die Aktionen des Spiels gelegt. Entschieden, siehe unten |
| Sprache im Launcher wählen | die passende `Word.pxw` laden |
| Alle vier Spiele in einem Launcher | Spiel wählen, Spielstände je Spiel |
| Mods | Dateien aus einem Mod-Ordner vor `data.csa` suchen. Weil Texturen, Szenen und Skripte einzelne Dateien sind, wäre fast alles austauschbar |
| Szenen der Entwickler starten | Startparameter für eine andere Szene, hilft auch beim Testen |
| AI Model für Upscaling |
Eigene Mods dürfen keine Originaldateien enthalten.

### Tastenbelegung und Tastenbilder

In `work/kenney_input-prompts_1.5.zip` liegt ein Icon-Set für die Tasten: "Input Prompts" 1.5 von [Kenney](https://www.kenney.nl), Lizenz CC0. Es darf also ins Repo, mit Eintrag in `CREDITS.md`. Nur die benutzten Bilder übernehmen, nicht das ganze Paket. Jedes Set gibt es als PNG in zwei Größen, als Vektor und als Schrift.

Beantwortet am 2026-12-26: Tastatur, Xbox, PS4, PS5 und Switch, auf Windows, macOS und Linux; alles umbelegbar; Tastenbilder nur dort, wo das Spiel selbst welche zeigt; Vibration, wo es passt. Die Entscheidung steht in `AGENTS.md`. Die Fragen waren:

1. **Welche Geräte?** Bilder gibt es für Tastatur und Maus, Xbox Series, PlayStation, Switch, Switch 2, GameCube, Wii, Wii U, Steam Controller, Steam Deck, Steam Frame, Touch, Playdate, Meta Quest und Valve Index.
2. **Umbelegen?** Feste Belegung oder jede Taste änderbar, und wo: im Launcher, im Spiel oder beides?
3. **Tastenbilder im Spiel?** Sollen Hinweise die Tasten des Geräts zeigen, das man gerade benutzt, und beim Wechsel mitwechseln?
4. **Extras?** Zum Beispiel Vibration, Launcher mit Controller bedienen, Maus über den Stick.

## 14. Risiken und offene Fragen

### Technische Risiken

| Risiko | Warum | Wie früh erkennen |
|---|---|---|
| Physik rechnet anders | ODE rechnet hier mit x87. Direct3D 9 stellt die FPU beim Anlegen des Geräts auf 24 Bit Genauigkeit um, außer das Spiel verlangt `D3DCREATE_FPU_PRESERVE`. Übersetzter Code, der immer in `double` rechnet, bekommt dann andere Ergebnisse als das Original | M2: die Flags bei `CreateDevice` auslesen. M5: dieselbe Fahrt in beiden vergleichen |
| Funktionen fehlen | keine Relocations, rund 3.800 indirekte Aufrufe | M1 und M2, jede unbekannte Adresse kommt in `config/` |
| `d3dx9_28.dll` fehlt beim Spieler | gehört nicht zu Windows | M7: beim Start prüfen und verständlich melden |
| Sonderwege für NVIDIA und ATI | auf alte Karten zugeschnitten | M3: beide Wege testen, notfalls einen neutralen Hersteller melden |
| Mehrere Threads | zwei Stellen starten welche, vermutlich fürs Laden und den Ton. Übersetzter Code mit globalen Registern verträgt keine zwei Threads zugleich | M2: herausfinden, was sie tun, dann den passenden Modus von pcrecomp wählen (globale Register oder eigener CPU-Zustand) |

### Fragen an Lina

- Name, Lizenz und Reihenfolge aus Abschnitt 1: passt das so?
- Welche Spiele sind vorhanden, als CD, ISO oder mit gepatchter EXE, und stimmen die Hashes?
- Soll das Projekt öffentlich werden, und ab welchem Meilenstein?

### Noch herauszufinden

- Woher kommt der Quelltext für `D3DXCreateEffect` ab Teil 2? In der EXE steht kein Effekt als Text. Vielleicht gehört er zu Schnee (`EnableSnowEffect` gibt es erst ab Teil 2) oder Wasser.
- Was bedeutet 0x100000 im Kopf von `data.csa`?
- Lassen sich Spielstände zwischen den Teilen übernehmen, und tut das Original das schon?
- Gibt es weitere Sprachen? In Teil 4 liegt eine Datei `GlobalPolish.pxo`.
- Arbeitet schon jemand daran? Eine kurze Suche fand nur [SSO Extract](https://ssoextract.pages.dev), ein Werkzeug zum Entpacken von Dateien dieser Engine, keine Recompilation.

## 15. Erster Prompt für die neue Session

> Lies KICKSTART.md ganz. Stell mir dann zuerst diese Fragen und warte auf die Antworten:
>
> 1. Soll ein privates GitHub-Repo angelegt werden, und unter welchem Namen? Wenn nein, bleibt alles lokal.
> 2. Passen die Vorschläge aus Abschnitt 1 (Name, Lizenz, erstes Spiel)?
> 3. Welche Spiele habe ich, und in welcher Form: CD, ISO oder ZIP mit gepatchter EXE?
>
> Prüfe danach, ob alles aus Abschnitt 2 installiert ist, und sag mir, was fehlt, bevor du etwas installierst.
>
> Richte das Projekt nach Abschnitt 8 ein und arbeite bis M0. Lies dafür das README und docs/PIPELINE.md von pcrecomp. `work/` ist der Arbeitsordner für meine Spielkopien. Er steht in der `.gitignore`: Prüf das mit `git check-ignore work`, bevor ich etwas hineinlege. In einem ZIP liegen das ISO und daneben eine gepatchte `PXStudioEngine.exe`. Beide Formen müssen am Ende laufen, die EXE von der CD und die gepatchte, weil manche von CD spielen. Erkenne sie an den Hashes aus Abschnitt 4 und teste mit beiden.
>
> Committe keine Spieldaten und keinen übersetzten Code. Pushe nur, wenn ich Ja gesagt habe. Halte dich bei übernommenem Code an die Lizenzen aus Abschnitt 7 und trag ihn in `CREDITS.md` ein. Was pcrecomp nicht kann, baust du selbst, Abschnitt 5 hat die Liste.
>
> Sag mir am Ende, was gebaut und getestet ist und was nicht. Fang danach mit M1 an: Teil 3 übersetzen und die Instruktionen auflisten, die pcrecomp noch nicht kann.

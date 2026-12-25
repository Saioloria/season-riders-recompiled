# Discs

The installer is InstallShield 11.5 on all four discs. The layout of its archives is in
[KICKSTART.md](../../KICKSTART.md), section 4.

## Languages

`Word.pxw` and `Help.mht` are in the archive several times under the same name. The file groups tell them apart: each
group names a range of files.

| Group | Language |
|---|---|
| `DataEnglish` | English |
| `DataGerman` | German |
| `DataSwedish` | Swedish |
| `DataNorwegian` | Norwegian |
| `DataFinnish` | Finnish |
| `DataCzech` | Czech |
| `DataHungarian` | Hungarian |

The group `Files` holds the executable, the icon, `data.csa` and `init.txt`. On the Autumn disc there is also a group
`Data` with one more `Word.pxw`. Its language is not known.

In this version of InstallShield, the first and last file of a group are at `+0x16` and `+0x1A` of the group descriptor.
pcrecomp's `isextract.py` reads them at `+0x4C` and `+0x50`, which is right only up to version 5. `tools/unpack.py`
therefore reads the groups itself.

## The two forms of the executable

Checked for all four games: the executable from the CD and the patched one have the same size and differ in exactly one
byte.

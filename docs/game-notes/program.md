# Program

All numbers are for engine build `2007-12`, translated with pcrecomp `c5ef977`.

## Translation

- 13,542 entry points: 7,837 translated functions and 5,705 further entries into them.
- 435,438 instructions. All of them have a translation.
- The patched executable gives the same code except for `0x00403BF0`, the function with the changed byte. Six pieces of
  code behind it become entries of their own.

## Code that is not translated

Between the functions there are gaps. Most hold jump tables. 14 hold code that nothing in the program refers to:

| Address | Bytes | What it is |
|---|---|---|
| `0x00553367` | 89 | jumps to imported functions, most of them from D3DX |
| `0x0055999E` | 34 | helper of the exception handling |
| `0x0055DDAA`, `0x0055DFD3`, `0x0055E0B5` | 664 | helpers of the C library's maths functions |
| `0x0055E77A` | 70 | 64-bit multiplication of the C library |
| `0x00401E3F`, `0x00404EE0`, `0x00404F00`, `0x004465FD`, `0x004ED85F`, `0x004F394F`, `0x004FC81D`, `0x0053AE7F` | 141 | not looked at, 16 to 19 bytes each |

If a run reaches one of them, the program stops with its address, and it goes into `extra_entries`.

## x87

- The translation calculates in `double`. This matches the CPU as long as it is set to 53-bit precision, which is what
  the C library sets at the start. Direct3D 9 may lower it to 24 bit, see the risks in
  [KICKSTART.md](../../KICKSTART.md), section 14.
- The position of the x87 stack and the exception flags in the status word are not kept. 3,481 places read the status
  word into `ax`, and all but one of those that use it test only the result of a comparison, which is kept. The exception
  is `0x0055E09C` in the C library, which tests the flag for an inexact result. Two more functions of the C library,
  `0x005626BA` and `0x005626C3`, read all exception flags.

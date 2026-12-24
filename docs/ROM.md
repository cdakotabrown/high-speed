# The cartridge
| | | source |
|---|---|---|
| header | NES 2.0, `4E45531A 0808 7078 0000 0007 0000 0001` | bytes 0-15 |
| region | NTSC | header |
| SHA-1 of the file | `317026911e2bf7bc8d5354efe4f5075aa5ac4b5b` | sha1sum |
| without the header | `63b1b7addd85f6df6ac46fa076a30c5bcb45590a` | sha1sum |
| mapper, board | 119, TQROM (an MMC3 with CHR ROM and CHR RAM together) | header, Mesen2 |
| PRG ROM, CHR ROM, CHR RAM | 128 KiB, 64 KiB, 8 KiB | header, file size, Mesen2 |
| work RAM, battery | none | header; Mesen2 reports size 0 |
| MMC3 modes in play | PRG mode 1, CHR mode 1 | Mesen2, frame 1000 |
| fixed banks | 14 at `$8000`, 15 at `$E000` | register log |
| switchable | in pairs: even bank at `$A000`, the odd one after it at `$C000`; F:FFDE | register log |
| vectors | NMI `$FF4F`, RESET `$FFD6`, IRQ `$FF82` (goes on through `$0018`) | last bank |
| logic runs in | the NMI; the frame is over at F:FA70, `jmp` to itself | disassembly |
| calls between pairs | F:FE80: A = entry * 3, Y = pair; each pair begins with a table of `jmp` | disassembly |
| code runs from RAM | yes: `$0740`, drawing of the rotating ball, built by bank 12. It uses the stack pointer to read data; masks at `$0188` | coverage log |
| splits | MMC3 scanline IRQ | disassembly |

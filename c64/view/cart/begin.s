; The PRG starts at $080d (its BASIC line is SYS 2061): the cartridge copies the program to RAM and goes there.
.globl begin
.set begin, 0x080d

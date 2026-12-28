/* The Amiga build has no library. core/test/bench.c includes this header and calls printf; main.c makes printf
   into tell_printf, which keeps the numbers in the told words (tell.h). Nothing else of stdio is used. */
#ifndef AMIGA_STDIO_STUB_H
#define AMIGA_STDIO_STUB_H
#endif

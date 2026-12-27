#ifndef NN_SHIM_STDIO_H
#define NN_SHIM_STDIO_H
#include <stddef.h>
typedef struct nn_file FILE;      /* Stub for FILE and SEEK_SET. This build has no file I/O, so the NES core file hooks fail. */
enum { SEEK_SET = 0, SEEK_CUR = 1, SEEK_END = 2 };
#endif

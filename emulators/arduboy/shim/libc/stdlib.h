#ifndef MINI_STDLIB_H
#define MINI_STDLIB_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void *malloc(size_t);
void *realloc(void *, size_t);
void *calloc(size_t, size_t);
void free(void *);
int abs(int);
long labs(long);
int atoi(const char *);
char *itoa(int, char *, int);
int rand(void);
void srand(unsigned);
#define RAND_MAX 32767
#ifdef __cplusplus
}
#endif
#endif

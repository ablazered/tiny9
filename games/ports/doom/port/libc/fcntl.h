/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 64
#define O_TRUNC 512
#define O_BINARY 0
int open(const char *p, int f, ...);
int close(int fd);
int read(int fd, void *b, unsigned n);
int write(int fd, const void *b, unsigned n);

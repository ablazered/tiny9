/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <stddef.h>
int usleep(unsigned us);
int access(const char *p, int m);
int unlink(const char *p);
#define R_OK 4
#define F_OK 0

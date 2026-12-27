/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <sys/types.h>
struct timeval { long tv_sec; long tv_usec; };
int gettimeofday(struct timeval *t, void *z);

/*
 * compat.c - minimal bare-metal POSIX fallbacks for MAME 2003 / libretro-common
 * on Circle-newlib (weak symbols so native newlib implementations win if
 * present).
 *
 * Part of the RPIMultiEmu project.
 *
 * This port layer is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>

#include "../host.h"
#include "libretro.h"

/* Bare-metal libretro-common features_cpu implementations (replaces
 * libretro-common/features/features_cpu.c which expects POSIX/OS timers). */

retro_time_t cpu_features_get_time_usec(void)
{
	return (retro_time_t)(host_time() * 1000000.0);
}

retro_perf_tick_t cpu_features_get_perf_counter(void)
{
	return (retro_perf_tick_t)(host_time() * 1000000.0);
}

void cpu_features_perf_calibrate(retro_time_t now)
{
	(void)now;
}

retro_time_t cpu_features_perf_to_usec(retro_perf_tick_t ticks)
{
	return (retro_time_t)ticks;
}

retro_perf_tick_t cpu_features_perf_from_usec(retro_time_t usec)
{
	return usec > 0 ? (retro_perf_tick_t)usec : 0;
}

void retro_sleep_until_us(retro_time_t deadline)
{
	retro_time_t now = cpu_features_get_time_usec();
	if (deadline > now)
		host_sleep_us((unsigned)(deadline - now));
}

uint64_t cpu_features_get(void)
{
	return RETRO_SIMD_NEON | RETRO_SIMD_ASIMD;
}

unsigned cpu_features_get_core_amount(void)
{
	return 4;
}

unsigned cpu_features_get_core_amount_physical(void)
{
	return 4;
}

size_t cpu_features_get_processor_order(unsigned *s, size_t len)
{
	size_t n = len < 4 ? len : 4;
	for (size_t i = 0; i < n; i++)
		s[i] = (unsigned)i;
	return n;
}

void cpu_features_get_model_name(char *name, int len)
{
	if (name && len > 0)
		snprintf(name, (size_t)len, "Raspberry Pi ARMv8");
}

__attribute__((weak))
int nanosleep(const struct timespec *req, struct timespec *rem)
{
	(void)rem;
	if (!req) {
		errno = EINVAL;
		return -1;
	}
	uint64_t us = (uint64_t)req->tv_sec * 1000000ULL +
	              (uint64_t)(req->tv_nsec / 1000L);
	if (us > 0)
		host_sleep_us((unsigned)us);
	return 0;
}

__attribute__((weak))
int ftruncate(int fd, off_t length)
{
	(void)fd;
	(void)length;
	return 0;
}

__attribute__((weak))
int fsync(int fd)
{
	(void)fd;
	return 0;
}

__attribute__((weak))
int clock_gettime(clockid_t clk_id, struct timespec *tp)
{
	(void)clk_id;
	if (!tp) {
		errno = EINVAL;
		return -1;
	}
	double t = host_time();
	tp->tv_sec = (time_t)t;
	tp->tv_nsec = (long)((t - (double)tp->tv_sec) * 1000000000.0);
	return 0;
}

__attribute__((weak))
char *realpath(const char *path, char *resolved_path)
{
	if (!path)
		return NULL;
	if (!resolved_path) {
		size_t n = strlen(path) + 1;
		resolved_path = (char *)malloc(n);
		if (!resolved_path)
			return NULL;
		memcpy(resolved_path, path, n);
		return resolved_path;
	}
	strcpy(resolved_path, path);
	return resolved_path;
}

__attribute__((weak))
int access(const char *path, int mode)
{
	(void)mode;
	if (!path || !*path)
		return -1;
	FILE *f = fopen(path, "rb");
	if (f) {
		fclose(f);
		return 0;
	}
	return -1;
}

__attribute__((weak))
int fseeko(FILE *stream, off_t offset, int whence)
{
	return fseek(stream, (long)offset, whence);
}

__attribute__((weak))
off_t ftello(FILE *stream)
{
	return (off_t)ftell(stream);
}

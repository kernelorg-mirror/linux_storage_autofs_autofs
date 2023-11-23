/* ----------------------------------------------------------------------- *
 *
 *  Copyright 2023 Ian Kent <raven@themaw.net>
 *  Copyright 2023 Red Hat, Inc.
 *  All rights reserved.
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, Inc., 675 Mass Ave, Cambridge MA 02139,
 *  USA; either version 2 of the License, or (at your option) any later
 *  version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 * ----------------------------------------------------------------------- */
#ifndef MISC_H
#define MISC_H
#include <stdio.h>

void dump_core(void);
void open_mutex_lock(void);
void open_mutex_unlock(void);
int open_fd(const char *path, int flags);
int open_fd_mode(const char *path, int flags, int mode);
int open_pipe(int pipefd[2]);
int open_sock(int domain, int type, int protocol);
FILE *open_fopen_r(const char *path);
FILE *open_setmntent_r(const char *table);
#endif

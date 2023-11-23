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
#include <sys/socket.h>
#include <signal.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>
#include <string.h>
#include <fcntl.h>
#include <pthread.h>
#include <mntent.h>

#include "log.h"
#include "misc.h"

#define MAX_ERR_BUF	128

static pthread_mutex_t open_mutex = PTHREAD_MUTEX_INITIALIZER;

void dump_core(void)
{
	sigset_t segv;

	sigemptyset(&segv);
	sigaddset(&segv, SIGSEGV);
	pthread_sigmask(SIG_UNBLOCK, &segv, NULL);

	raise(SIGSEGV);
}

void open_mutex_lock(void)
{
	int _o_lock = pthread_mutex_lock(&open_mutex);
	if (_o_lock)
		fatal(_o_lock);
}

void open_mutex_unlock(void)
{
	int _o_unlock = pthread_mutex_unlock(&open_mutex);
	if (_o_unlock)
		fatal(_o_unlock);
}

/*
 * Use CLOEXEC flag for open(), pipe(), fopen() (read-only case) and
 * socket() if possible.
 */
static int cloexec_works = 0;

static void check_cloexec(int fd)
{
	if (cloexec_works == 0) {
		int fl = fcntl(fd, F_GETFD);
		if (fl != -1)
			cloexec_works = (fl & FD_CLOEXEC) ? 1 : -1;
	}
	if (cloexec_works > 0)
		return;
	fcntl(fd, F_SETFD, FD_CLOEXEC);
	return;
}

int open_fd(const char *path, int flags)
{
	int fd;

	open_mutex_lock();
#if defined(O_CLOEXEC) && defined(SOCK_CLOEXEC)
	if (cloexec_works != -1)
		flags |= O_CLOEXEC;
#endif
	fd = open(path, flags);
	if (fd == -1) {
		char buf[MAX_ERR_BUF];
		char *estr;

		open_mutex_unlock();
		estr = strerror_r(errno, buf, sizeof(buf));
		logerr("failed to open file: %s", estr);
		return -1;
	}
	check_cloexec(fd);
	open_mutex_unlock();
	return fd;
}

int open_fd_mode(const char *path, int flags, int mode)
{
	int fd;

	open_mutex_lock();
#if defined(O_CLOEXEC) && defined(SOCK_CLOEXEC)
	if (cloexec_works != -1)
		flags |= O_CLOEXEC;
#endif
	fd = open(path, flags, mode);
	if (fd == -1) {
		char buf[MAX_ERR_BUF];
		char *estr;

		open_mutex_unlock();
		estr = strerror_r(errno, buf, sizeof(buf));
		logerr("failed to open file: %s", estr);
		return -1;
	}
	check_cloexec(fd);
	open_mutex_unlock();
	return fd;
}

int open_pipe(int pipefd[2])
{
	char buf[MAX_ERR_BUF];
	char *estr;
	int ret;

	open_mutex_lock();
#if defined(O_CLOEXEC) && defined(SOCK_CLOEXEC) && defined(HAVE_PIPE2)
	if (cloexec_works != -1) {
		ret = pipe2(pipefd, O_CLOEXEC);
		if (ret != -1)
			goto done;
		if (errno != EINVAL)
			goto err;
	}
#endif
	ret = pipe(pipefd);
	if (ret == -1)
		goto err;
	check_cloexec(pipefd[0]);
	check_cloexec(pipefd[1]);
#if defined(O_CLOEXEC) && defined(SOCK_CLOEXEC) && defined(HAVE_PIPE2)
done:
#endif
	open_mutex_unlock();
	return 0;
err:
	open_mutex_unlock();
	estr = strerror_r(errno, buf, sizeof(buf));
	logerr("failed to open pipe: %s", estr);
	return -1;
}

int open_sock(int domain, int type, int protocol)
{
	int fd;

	open_mutex_lock();
#ifdef SOCK_CLOEXEC
	if (cloexec_works != -1)
		type |= SOCK_CLOEXEC;
#endif
	fd = socket(domain, type, protocol);
	if (fd == -1) {
		char buf[MAX_ERR_BUF];
		char *estr;

		open_mutex_unlock();
		estr = strerror_r(errno, buf, sizeof(buf));
		logerr("failed to open socket: %s", estr);
		return -1;
	}
	check_cloexec(fd);
	open_mutex_unlock();
	return fd;
}

FILE *open_fopen_r(const char *path)
{
	FILE *f;

	open_mutex_lock();
#if defined(O_CLOEXEC) && defined(SOCK_CLOEXEC)
	if (cloexec_works != -1) {
		f = fopen(path, "re");
		if (f != NULL) {
			check_cloexec(fileno(f));
			open_mutex_unlock();
			return f;
		}
	}
#endif
	f = fopen(path, "r");
	if (f == NULL) {
		char buf[MAX_ERR_BUF];
		char *estr;

		open_mutex_unlock();
		estr = strerror_r(errno, buf, sizeof(buf));
		logerr("failed to open file: %s", estr);
		return NULL;
	}
	check_cloexec(fileno(f));
	open_mutex_unlock();
	return f;
}

FILE *open_setmntent_r(const char *table)
{
	FILE *tab;

	open_mutex_lock();
#if defined(O_CLOEXEC) && defined(SOCK_CLOEXEC)
	if (cloexec_works != -1) {
		tab = setmntent(table, "re");
		if (tab != NULL) {
			check_cloexec(fileno(tab));
			open_mutex_unlock();
			return tab;
		}
	}
#endif
	tab = fopen(table, "r");
	if (tab == NULL) {
		char buf[MAX_ERR_BUF];
		char *estr;

		open_mutex_unlock();
		estr = strerror_r(errno, buf, sizeof(buf));
		logerr("failed to open mount table: %s", estr);
		return NULL;
	}
	check_cloexec(fileno(tab));
	open_mutex_unlock();
	return tab;
}

/* ----------------------------------------------------------------------- *
 *
 *  mount_cifs.c      - module to mount a cifs filesystem.
 *
 *   Copyright 2026 Ian Kent <raven@themaw.net>
 *   Copyright 2026 Red Hat, Inc.
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, Inc., 675 Mass Ave, Cambridge MA 02139,
 *   USA; either version 2 of the License, or (at your option) any later
 *   version; incorporated herein by reference.
 *
 * ----------------------------------------------------------------------- */

#include <stdio.h>
#include <malloc.h>
#include <string.h>
#include <sys/param.h>
#include <sys/types.h>
#include <sys/stat.h>

#define MODULE_MOUNT
#include "automount.h"

#define MODPREFIX "mount(cifs): "

int mount_version = AUTOFS_MOUNT_VERSION;	/* Required by protocol */

static struct mount_mod *mount_generic = NULL;
static int init_ctr = 0;

int mount_init(void **context)
{
	/* Make sure we have the local mount method available */
	if (!mount_generic) {
		if ((mount_generic = open_mount("generic", MODPREFIX)))
			init_ctr++;
	} else
		init_ctr++;

	return !mount_generic;
}

int mount_reinit(void **context)
{
	return 0;
}

int mount_mount(struct autofs_point *ap, const char *root, const char *name, int name_len,
		const char *what, const char *fstype, const char *options,
		void *context)
{
	void (*mountlog)(unsigned int, const char*, ...) = &log_debug;
	char *cifsoptions = NULL;
	struct mapent *me;
	int err = 1;

	if (ap->flags & MOUNT_FLAG_REMOUNT)
		return 0;

	if (defaults_get_mount_verbose())
		mountlog = &log_info;

	mountlog(ap->logopt,
		 MODPREFIX "root=%s name=%s what=%s, fstype=%s, options=%s",
		 root, name, what, fstype, options);

	if (options) {
		const char *comma;
		char *opts;
		int krb5 = 0;
		int cruid = 0;
		int opts_len;

		opts_len = strlen(options) + 1;
		opts = cifsoptions = malloc(opts_len + 1);
		if (!cifsoptions)
			return 1;

		memset(cifsoptions, '\0', opts_len + 1);

		for (comma = options; *comma != '\0';) {
			const char *cp;
			const char *end;

			while (*comma == ',')
				comma++;

			/* Skip leading white space */
			while (*comma == ' ' || *comma == '\t')
				comma++;

			cp = comma;
			while (*comma != '\0' && *comma != ',')
				comma++;

			/* Skip trailing white space */
			end = comma - 1;
			while (*comma == ' ' || *comma == '\t')
				end--;

			opts_len = end - cp + 1;

			if (_strncmp("sec=krb5", cp, opts_len) == 0 ||
			    _strncmp("sec=krb5i", cp, opts_len) == 0)
				krb5 = 1;
			else if (strstr(cp, "cruid=") == cp)
				cruid = 1;

			memcpy(opts, cp, comma - cp + 1);
			opts += comma - cp + 1;
		}

		if (krb5 && !cruid) {
			error(ap->logopt, MODPREFIX
				"Kerberos option requires the cruid option");
			goto out;
		}

		if (krb5) {
			me = lookup_source_mapent(ap, name, LKP_DISTINCT);
			if (me) {
				error(ap->logopt, MODPREFIX
				      "failed to locate map entry for mount");
				goto out;
			}
			cache_disable_negative(me);
		}

		mountlog(ap->logopt, MODPREFIX "cifs options=\"%s\"", cifsoptions);
	}

	err = mount_generic->mount_mount(ap, root, name, name_len,
			       what, "cifs", cifsoptions, mount_generic->context);
out:
	if (cifsoptions)
		free(cifsoptions);
	return err;
}

int mount_done(void *context)
{
	int rv = 0;

	if (--init_ctr == 0) {
		rv = close_mount(mount_generic);
		mount_generic = NULL;
	}
	return rv;
}

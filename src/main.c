/*
 * main.c
 *
 * Copyright (C) 2020 IOPSYS Software Solutions AB. All rights reserved.
 *
 * See LICENSE file for license related information.
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <libubox/uloop.h>
#include <libubox/ustream.h>
#include <libubox/utils.h>
#include <libubus.h>


#include "timer.h"
#include "worker.h"
#include "config.h"
#include "cmdu.h"
#include "cmdu_ackq.h"
#include "i1905_dm.h"
#include "i1905.h"


void do_daemonize(const char *pidfile)
{
	char buf[128] = {0};
	int flags;
	int f;

	daemon(0, 0);

	if (!pidfile)
		return;

	f = open(pidfile, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR);
	if (f) {
		flags = fcntl(f, F_GETFD);
		if (flags != -1) {
			flags |= FD_CLOEXEC;
			fcntl(f, F_SETFD, flags);
		}
		if (lockf(f, F_TLOCK, 0) < 0) {
			fprintf(stderr, "File '%s' exists. Aborting...\n",
				pidfile);
			exit(-1);
		}
		ftruncate(f, 0);
		snprintf(buf, sizeof(buf), "%ld\n", (long)getpid());
		write(f, buf, strlen(buf));
	}
}

static void usage(void)
{
	fprintf(stderr, "Usage: i1905d [options]\n");
	fprintf(stderr, "\n");
	fprintf(stderr, "options:\n");
	fprintf(stderr, "   -h               usage\n");
	fprintf(stderr, "   -s <socket path> ubus socket\n");
	fprintf(stderr, "   -d,              debug mode; i.e. don't daemonize\n");
	fprintf(stderr, "   -p <pidfile>     pid file path\n");
	fprintf(stderr, "\n");
}

int main(int argc, char **argv)
{
	const char *ubus_socket = NULL;
	struct ubus_context *ubus_ctx;
	struct i1905_config cfg = {0};
	const char *pidfile = NULL;
	bool daemonize = true;
	void *i1905_handle;
	int ret;
	int ch;

	while ((ch = getopt(argc, argv, "hdp:s:")) != -1) {
		switch (ch) {
		case 'h':
			usage();
			exit(0);
		case 's':
			ubus_socket = optarg;
			break;
		case 'd':
			daemonize = false;
			break;
		case 'p':
			pidfile = optarg;
			break;
		default:
			break;
		}
	}


	argc -= optind;
	argv += optind;

	if (!pidfile)
		pidfile = "/var/run/i1905.pid";

	if (daemonize)
		do_daemonize(pidfile);

	uloop_init();
	ubus_ctx = ubus_connect(ubus_socket);
	if (!ubus_ctx) {
		fprintf(stderr, "Failed to connect to ubus\n");
		return -1;
	}
	ubus_add_uloop(ubus_ctx);
	cfg.uctx = ubus_ctx;

	ret = i1905_init(&i1905_handle, &cfg);
	if (ret) {
		fprintf(stderr, "i1905: Failed to init.\n");
		goto out_exit;
	}

	uloop_run();

	i1905_exit(i1905_handle);

out_exit:
	uloop_done();
	return 0;
}

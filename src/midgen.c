/*
 * midgen.c - 1905 CMDU mid generator
 *
 * Copyright (C) 2021 IOPSYS Software Solutions AB. All rights reserved.
 *
 * See LICENSE file for license related information.
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>

uint16_t g_mid;
pthread_mutex_t g_mid_lock = PTHREAD_MUTEX_INITIALIZER;

static void get_randombytes(uint8_t *buf, int num)
{
	unsigned int seed = (unsigned int)time(NULL);
	int i;

	srand(seed);
	for (i = 0; i < num; i++)
		buf[i] = rand_r(&seed) & 0xff;
}

uint16_t cmdu_init_mid(void)
{
	uint8_t b[2];
	uint16_t mid;

	get_randombytes(b, 2);
	pthread_mutex_lock(&g_mid_lock);
	g_mid = *(uint16_t *)b;
	if (g_mid == 0)
		g_mid = 1;

	mid = g_mid;
	fprintf(stderr, "init mid = 0x%04x\n", mid);
	pthread_mutex_unlock(&g_mid_lock);

	return mid;
}

uint16_t cmdu_get_next_mid(void)
{
	uint16_t mid;

	pthread_mutex_lock(&g_mid_lock);
	g_mid++;
	if (g_mid == 0xffff)
		g_mid++;
	mid = g_mid;
	fprintf(stderr, "next mid = %hu (0x%04x)\n", mid, mid);
	pthread_mutex_unlock(&g_mid_lock);

	return mid;
}

void __attribute__ ((constructor)) libmidgen_init(void)
{
	cmdu_init_mid();
}

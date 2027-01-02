/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef LAUNCHER_UPDATES_H
#define LAUNCHER_UPDATES_H
#ifndef _WIN32
#include <fcntl.h>
#include <spawn.h>
#include <signal.h>
#include <sys/wait.h>
#include <errno.h>
#ifdef __APPLE__
#include <crt_externs.h>
#else
extern char **environ;
#endif
#endif

typedef struct {
    PackDownload info;
    char path[96], sha[65], output[65], previous[65];
} PackRevision;

typedef struct {
    PackRevision packs[PACK_COUNT];
    char version[24], line[384];
    int used, row, game_size, progress, busy, applying, cancelled, restart;
    int checked, game_ok, packs_ok, packaged;
#ifdef _WIN32
    HANDLE process, input, output;
#else
    pid_t process;
    int input, output;
#endif
} Updates;
#endif

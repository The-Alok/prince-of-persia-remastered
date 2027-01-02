/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PACK_INSTALL_H
#define PACK_INSTALL_H
#include <SDL.h>
typedef struct {
    const char *id, *filename, *path;
    size_t size, output_size;
    const char *sha, *output_sha;
} PackDownload;
typedef struct {
    const PackDownload *download;
    const char *base, *output, *previous_sha;
    char *local;
    char url[1024];
    SDL_atomic_t cancel, percent, done;
    int success;
    char message[128];
} PackInstall;
const PackDownload *pack_catalog_entry(const char *id);
void pack_source(PackInstall *job, const char *directory, const char *id);
int pack_install_worker(void *context);
int pack_move_aside(const char *from, const char *to);
int pack_file_status(const char *path);
#endif

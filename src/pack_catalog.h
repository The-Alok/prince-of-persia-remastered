/* Shared launcher / F8 order. Keep IDs and filenames stable. */
#ifndef PACK_CATALOG_H
#define PACK_CATALOG_H
typedef struct { const char *id, *filename, *name; } PackInfo;
static const PackInfo candidate_paks[] = {
    {"mac_native_full", "res_mac_native_full.pak", "Macintosh Classic"},
    {"dos", "res_dos.pak", "DOS Classic"},
    {"mac_prince", "res_mac_prince.pak", "SNES Crimson"},
    {"snes_alt", "res_snes_alt.pak", "SNES Emerald"},
    {"snes", "res_snes.pak", "SNES Midnight"},
    {"sands_time", "res_sands_time.pak", "Sands Reimagined"}
};
#define PACK_COUNT ((int)(sizeof(candidate_paks)/sizeof(candidate_paks[0])))
#endif

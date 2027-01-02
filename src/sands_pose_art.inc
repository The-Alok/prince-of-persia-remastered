// SPDX-License-Identifier: GPL-3.0-or-later
// Local retouches in native left-facing pixels. Each palette is compacted
// independently. Match the original payload so editor exports with custom
// artwork are left alone. Never change the PAK, dimensions or SHPD origins.
static void sands_pose_art(SDL_Surface *image, const pak_entry_type *entry, const byte *payload) {
	int rid = entry->res_id;
	bool carried = !strcmp(entry->folder, "KIDSHEATH");
	if (!carried && strcmp(entry->folder, "KID")) return;
	if (entry->width * (size_t)entry->height + 3*entry->n_pal_colors != entry->data_size) return;
	Uint32 crc = SDL_crc32(0, payload, entry->data_size);

	if (rid == 425) {
		if (image->w != (carried ? 101 : 104) || image->h != 62 ||
		    crc != (carried ? 0x95a30647u : 0xfcf017beu)) return;
		// Jump A1. The reaching arm follows 424 and hides the far arm.
		// Space preserves the source, '.' clears it, '0'..'x' select
		// matching shades in the bare and sheathed palettes respectively.
		static const char *const upper[] = {
			"                        ...",
			"                  .LLLHVRSh..",
			"               LRPGT00_aaqthh..",
			"           .HVVQ[VT_\\\\eewwtbbh...",
			"       hnnhP[[[_[a_g[[dmwmuvmeii...",
			"     nswwsnVRZZP[LZ@[[dqmmcrrrnnidi..       .............",
			"    nwwxssh[R  PHDDB__ceddnrwwwrnni iid  ..................",
			"   hwsssnh^G;<<D<<B<<<\\V_dinrwrrrninrrnid ..................",
			"  .nsnhhd^W<< .<.@ <::E88]dinnrwwrn wrwrniid.................",
			"   hhd^^JJ   .....GE67<JJAS`dinnrrnrwxwrrniddo.....      ....",
			"   ^dW       .....C:6CFJ:85F]`diinnrwwwwrrnidd",
			"   W^       ......@36NS@:957SF]`diirrwwrrnnidd`",
			"            .....  8<A@@8772<SFS]dinrr nniidd``",
			"            ....AA=MNO<:7312:13FS]`din iid````d",
			"            ....K<6JXA<7352  <@IFS]`dddd``]]`di",
			"             ...<26U@777985335@WYSFS]]]]]]`din",
			"             ...33Cwl^YC< <<<<=OYRO]]```dinqq",
			"             ....1CppdOCCC<C<<>GFRh diinnkm",
			"              ...24<d<YdldYOC<<cdhh      j",
			"               ...75<Ohlplh^YC`cfh",
			"                 ....Cdplh^YO<\?dfhh",
			"                  ....^^OhdYC6",
			"                   ..   CYO<"
		};
		static const byte colors[2][73] = {
			{
				144,220,220,219,216,219,216,215,193,210,191,190,189,188,185,
				184,182,181,179,172,177,169,167,168,153,166,149,151,147,146,
				134,137,144,135,133,131,130,129,123,126,117,115,114,113,112,
				 96, 83, 92, 81, 80, 79, 76, 74, 75, 73, 67, 62, 60, 59, 57,
				 42, 40, 29, 26, 24, 25, 23, 22, 21, 20, 19, 18, 17
			},
			{
				253,135, 69, 68,134,134, 67, 80, 81, 63, 82, 64, 48, 72,107,
				 38, 65,108, 47, 90, 37, 52, 93, 66, 83,113, 53, 62, 35, 87,
				 86, 86, 46, 78,215, 54, 24, 26, 77, 91, 85, 40, 76, 60, 61,
				 55, 42, 73, 84, 27, 59, 45, 30,  5, 31,120, 11, 75,  3, 29,
				 56, 28, 44, 19,  8, 17, 20,  2,  7, 32, 16,  6,  9
			}
		};
		// KIDSHEATH trims two empty columns from the left.
		int trim = carried ? 2 : 0;
		for (int y=0; y<SDL_arraysize(upper); ++y) {
			byte *row = (byte*)image->pixels + y*image->pitch;
			for (int x=trim; upper[y][x]; ++x) {
				char c = upper[y][x];
				if (c != ' ') row[x-trim] = c == '.' ? 0 : colors[carried][c-'0'];
			}
		}
	} else {
		if (image->w != 58 || image->h != 84 ||
		    crc != (carried ? 0x7ee35d3bu : 0xd0f714b9u)) return;
		// Replace the second diagonal highlight inside the hair, leaving
		// the actual arc of the drawn sword above the crown intact.
		static const byte hair[2][6] = {
			{221,214,195,185,148,123}, {64,85,43,26,42,62}
		};
		static const char *locks[] = {
			"  2334321",
			" 244554332",
			" 3454443232",
			" 23433323232",
			"  1223221232",
			"    11221122",
			"     0121112",
			"      011112",
			"       00111",
			"          11"
		};
		for (int y=0; y<SDL_arraysize(locks); ++y) {
			byte *row = (byte*)image->pixels + (4+y)*image->pitch + 21;
			for (int x=0; locks[y][x]; ++x)
				if (locks[y][x] != ' ') row[x] = hair[carried][locks[y][x]-'0'];
		}
	}
}

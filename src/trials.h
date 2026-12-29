// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_TRIALS_H
#define PPR_TRIALS_H
enum { TRIAL_LEVELS=14 };
extern int trial_level;
extern Uint32 trial_ticks, trial_previous;
extern bool trial_saved, trial_picker_requested;
void trial_read(void);
Uint32 trial_best(int level_no);
Uint32 trial_target(int level_no,int rank);
int trial_medal(int level_no,Uint32 ticks);
void trial_reset(void);
void trial_complete(void);
bool show_trial_results(void);
void draw_trial_clock(void);
#endif

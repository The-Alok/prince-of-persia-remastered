// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef PPR_REWIND_H
#define PPR_REWIND_H
extern byte enable_time_assists;
bool time_assists_active(void);
bool rewind_available(void);
void rewind_reset(void);
void rewind_request(void);
void rewind_frame(void);
const char *continue_prompt(void);
#endif

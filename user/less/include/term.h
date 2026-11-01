/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Project GreenJade contributors
 *
 * Terminfo names OpenBSD less/screen.c reads. Not a curses library.
 * The strings are xterm/ANSI. The SSH client paints them.
 */
#ifndef GJ_LESS_TERM_H
#define GJ_LESS_TERM_H

int setupterm(const char *szTerm, int nFd, int *pnErr);
char *tparm(const char *szCap, long n1, long n2, long n3, long n4, long n5,
            long n6, long n7, long n8, long n9);
int tputs(const char *szCap, int nAffcnt, int (*pfnPutc)(int));

extern int lines;
extern int columns;
extern int auto_right_margin;
extern int eat_newline_glitch;
extern int memory_above;
extern int memory_below;
extern int magic_cookie_glitch;
extern int hard_copy;

extern char *keypad_xmit;
extern char *keypad_local;
extern char *enter_ca_mode;
extern char *exit_ca_mode;
extern char *clr_eol;
extern char *clr_eos;
extern char *clear_screen;
extern char *cursor_address;
extern char *enter_standout_mode;
extern char *exit_standout_mode;
extern char *enter_underline_mode;
extern char *exit_underline_mode;
extern char *enter_bold_mode;
extern char *exit_attribute_mode;
extern char *enter_blink_mode;
extern char *flash_screen;
extern char *cursor_home;
extern char *cursor_to_ll;
extern char *carriage_return;
extern char *insert_line;
extern char *scroll_reverse;
extern char *key_right;
extern char *key_left;
extern char *key_up;
extern char *key_down;
extern char *key_ppage;
extern char *key_npage;
extern char *key_home;
extern char *key_end;
extern char *key_dc;

#endif

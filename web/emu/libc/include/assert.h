/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef assert
#define assert(c) ((c) ? (void)0 : __builtin_trap())
#endif

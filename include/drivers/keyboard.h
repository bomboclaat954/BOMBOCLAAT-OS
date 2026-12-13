/* BOMBOCLAAT-OS - simple x86_64 operating system
 * Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef KEYBOARD_H
#define KEYBOARD_H
#include <fs/vfs.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ARROW_UP 0x48
#define ARROW_DOWN 0x50
#define ARROW_LEFT 0x4B
#define ARROW_RIGHT 0x4D

extern int shift_pressed;
extern int caps_lock;

char get_ascii(unsigned char scancode);
void keyboard_init();
int64_t keyboard_read(vfs_rw_args_t args);
void keyboard_handler();

#ifdef __cplusplus
}
#endif

#endif

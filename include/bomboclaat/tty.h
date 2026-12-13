/* BOMBOCLAAT-OS - simple x86_64 operating system
 * Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef TTY_H
#define TTY_H
#include <fs/vfs.h>
#include <stdint.h>

extern vfs_inode_t *tty_inode;

int64_t tty_write(vfs_rw_args_t args);
int tty_init();

#endif

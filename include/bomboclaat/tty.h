/* BOMBOCLAAT-OS - simple x86_64 operating system
 * Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef TTY_H
#define TTY_H
#include <stdint.h>
#include <fs/vfs.h>

extern vfs_inode_t *tty_inode;

int64_t tty_write(struct vfs_inode *inode, void *buffer, uint64_t size, uint64_t offset);
int tty_init();

#endif

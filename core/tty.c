/*
 * BOMBOCLAAT-OS - simple x86_64 operating system
 * Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */
#include <fs/devfs.h>
#include <fs/vfs.h>
#include <bomboclaat/types.h>
#include <bomboclaat/kprintf.h>
#include <bomboclaat/tty.h>
#include <memory/stack.h>

#define TTY_BUF_MAX 8192

struct dev_ops tty_ops = {
    .read = NULL,
    .write = tty_write,
};
dev_t tty;

int64_t tty_write(struct vfs_inode *inode, void *buffer, uint64_t size, uint64_t offset)
{
    if (!buffer)
        return -1;

    kprintf((char *)buffer);
    return 0;
}

int tty_init()
{
    tty.data_stack_size = 0;
    tty.name = "tty";
    tty.ops = &tty_ops;
    tty.data_stack.top = 0;

    if (devfs_register_device(&tty) != 0)
        log(LOG_ERR, "/dev/tty init error");

    return 0;
}

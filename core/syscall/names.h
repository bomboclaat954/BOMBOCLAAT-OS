/* BOMBOCLAAT-OS - simple x86_64 operating system
 * Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef SYSCALL_NAMES_H
#define SYSCALL_NAMES_H

const char *sys_names[] = {
    "SYS_GETPID", "SYS_FORK",     "SYS_EXECVE", "SYS_WAITPID",
    "SYS_EXIT",   "SYS_FRBUFINF", "SYS_UNAME",  "SYS_REBOOT",
    "SYS_SBRK",   "SYS_FOPEN",    "SYS_FREAD",  "SYS_FWRITE",
    "SYS_FCLOSE", "SYS_CLS",      "SYS_SPAWN",  "SYS_SIGSEND",
};

#endif

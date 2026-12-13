/* BOMBOCLAAT-OS - simple x86_64 operating system
 * Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef VFS_H
#define VFS_H

#include <bomboclaat/types.h>
#include <stdint.h>
#define VFS_MODE_DIR 0
#define VFS_MODE_FILE 1
#define VFS_MODE_DEV 2
#define MAX_FILESYSTEMS 16
#define VFS_NAME_MAX 128

struct vfs_inode;
struct device;

typedef struct vfs_rw_args {
    struct vfs_inode *inode;
    void *buffer;
    uint64_t size;
    uint64_t offset;
} vfs_rw_args_t;

struct vfs_inode_ops {
    int64_t (*read)(vfs_rw_args_t args);
    int64_t (*write)(vfs_rw_args_t args);
    int64_t (*delete)(vfs_rw_args_t args);
    struct vfs_inode *(*lookup)(struct vfs_inode *parent, char *name);
    struct vfs_inode *(*mkfile)(struct vfs_inode *parent, char *name);
    struct vfs_inode *(*mkdir)(struct vfs_inode *parent, char *name);
};

typedef struct filesystem {
    char *name;
    struct vfs_inode *(*mount)(struct device *dev, uint64_t flags);
    struct filesystem *next;
} filesystem_t;

typedef struct vfs_inode {
    uint64_t id;
    uint64_t size;
    uint32_t mode;
    uint64_t flags;
    struct vfs_inode_ops *ops;

    void *
        private_data; // you can save other structures here such as tmpfs_file_t
} vfs_inode_t;

typedef struct vfs_dentry {
    char name[VFS_NAME_MAX];
    vfs_inode_t *inode;
    struct vfs_dentry *parent;
    struct vfs_dentry *mounted;
    list_head_t children;
    list_head_t sibling;
} vfs_dentry_t;

typedef struct vfs_mount {
    struct vfs_dentry *mountpoint;
    struct vfs_inode *root_inode;
    struct vfs_mount *next;
} vfs_mount_t;

typedef struct vfs_file {
    struct vfs_inode *inode;
    uint64_t offset;
    uint32_t flags;
    uint32_t ref_count;
} vfs_file_t;

extern vfs_dentry_t *vfs_root_dentry;

int vfs_new_id();
int vfs_setup_inode(vfs_inode_t *inode);
int vfs_read(int fd, vfs_file_t **fd_table, void *buf, uint64_t size);
int vfs_write(int fd, vfs_file_t **fd_table, void *buf, uint64_t size);
vfs_inode_t *vfs_mkfile(vfs_inode_t *parent, char *name);
vfs_inode_t *vfs_mkdir(vfs_inode_t *parent, char *name);
int vfs_open(char *path, int flags, uint64_t *size_buf, vfs_file_t **fd_table);
int vfs_close(int fd, vfs_file_t **fd_table);
int parse_path(char *path, char *out_buf[]);
int vfs_find(const char *path, vfs_dentry_t **result);
int vfs_mount(void *dev, char *target, char *fs_type, uint64_t flags);
void vfs_register_fs(filesystem_t *fs);
int vfs_delete(int fd, vfs_file_t **fd_table);
void vfs_init();

#endif

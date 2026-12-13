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
// Kod spierdolony przez profesjonalistę
#include <bomboclaat/globals.h>
#include <bomboclaat/kprintf.h>
#include <bomboclaat/panic.h>
#include <errno.h>
#include <fs/devfs.h>
#include <fs/tmpfs.h>
#include <fs/vfs.h>
#include <lib/string.h>
#include <memory/kmalloc.h>
#include <memory/memtools.h>
#include <tasks/tasks.h>

vfs_dentry_t *vfs_root_dentry;
vfs_inode_t *root_inode;
filesystem_t *registered_filesystems;
int next_id = 0;

int vfs_new_id() { return next_id++; }

int vfs_setup_inode(vfs_inode_t *inode) {
    if (!inode)
        return 1;

    inode->id = vfs_new_id();
    inode->mode = 0;
    inode->size = 0;

    return 0;
}

int vfs_read(int fd, vfs_file_t **fd_table, void *buf, uint64_t size) {
    if (fd_table == NULL)
        return -1;
    if (fd < 0 || fd >= MAX_FILES_PER_TASK)
        return -1;

    vfs_file_t *file = fd_table[fd];
    if (file == NULL)
        return -1;

    struct vfs_inode *inode = file->inode;
    if (!inode->ops->read)
        return -1;

    vfs_rw_args_t args = {
        .buffer = buf,
        .inode = inode,
        .size = size,
        .offset = file->offset,
    };
    int bytes_read = inode->ops->read(args);
    if (bytes_read > 0)
        file->offset += bytes_read;

    return bytes_read;
}

int vfs_write(int fd, vfs_file_t **fd_table, void *buf, uint64_t size) {
    if (fd_table == NULL)
        return -1;
    if (fd < 0 || fd >= MAX_FILES_PER_TASK)
        return -1;

    vfs_file_t *file = fd_table[fd];
    if (file == NULL)
        return -1;

    struct vfs_inode *inode = file->inode;
    if (!inode->ops->write)
        return -1;

    vfs_rw_args_t args = {
        .buffer = buf,
        .inode = inode,
        .offset = file->offset,
        .size = size,
    };
    int bytes_written = inode->ops->write(args);
    if (bytes_written > 0)
        file->offset += bytes_written;

    return bytes_written;
}

vfs_inode_t *vfs_mkfile(vfs_inode_t *parent, char *name) {
    return parent->ops->mkfile(parent, name);
}

vfs_inode_t *vfs_mkdir(vfs_inode_t *parent, char *name) {
    return parent->ops->mkdir(parent, name);
}

int vfs_open(char *path, int flags, uint64_t *size_buf, vfs_file_t **fd_table) {
    if (fd_table == NULL)
        return -ESRCH;

    int fd = -1;
    for (int i = 0; i < MAX_FILES_PER_TASK; i++) {
        if (fd_table[i] == NULL) {
            fd = i;
            break;
        }
    }

    if (fd == -1)
        return -1;

    vfs_dentry_t *dentry = NULL;
    int rc = vfs_find(path, &dentry);
    if (rc < 0)
        return rc;
    if (!dentry || !dentry->inode)
        return -ENOENT;
    vfs_inode_t *inode = dentry->inode;

    vfs_file_t *file = (vfs_file_t *)kmalloc(sizeof(vfs_file_t));
    if (!file)
        return -1;

    file->inode = inode;
    file->flags = flags;
    file->offset = 0;
    file->ref_count = 1;

    fd_table[fd] = file;
    *size_buf = inode->size;
    return fd;
}

int vfs_close(int fd, vfs_file_t **fd_table) {
    if (fd_table == NULL)
        return ESRCH;
    if (fd < 0 || fd >= MAX_FILES_PER_TASK)
        return EMFILE;

    vfs_file_t *file = fd_table[fd];
    if (file == NULL)
        return ENOENT;

    fd_table[fd] = NULL;

    file->ref_count--;
    if (file->ref_count == 0)
        kfree(file);

    return 0;
}

int parse_path(char *path, char *out_buf[]) {
    int n = 0;
    char *ptr = path;

    while (*ptr == '/')
        ptr++;

    while (*ptr != '\0') {
        out_buf[n++] = ptr;

        while (*ptr != '\0' && *ptr != '/')
            ptr++;

        if (*ptr == '/') {
            *ptr = '\0';
            ptr++;
        }

        while (*ptr == '/')
            ptr++;
    }

    out_buf[n] = NULL;
    return n;
}

// This one was fucked up by Claude, not by me
static vfs_dentry_t *vfs_dentry_child(vfs_dentry_t *parent, const char *name) {
    vfs_dentry_t *child;
    list_for_each_entry(child, &parent->children, sibling) {
        if (strcmp(child->name, name) == 0)
            return child;
    }

    if (!parent->inode->ops || !parent->inode->ops->lookup)
        return NULL;

    vfs_inode_t *inode = parent->inode->ops->lookup(parent->inode, name);
    if (!inode)
        return NULL;

    child = kmalloc(sizeof(vfs_dentry_t));
    if (!child)
        return NULL;

    size_t length = strlen(name);
    if (length >= VFS_NAME_MAX) {
        kfree(child);
        return NULL;
    }
    memcpy((uint8_t *)child->name, (uint8_t *)name, length + 1);
    child->inode = inode;
    child->parent = parent;
    child->mounted = NULL;
    INIT_LIST_HEAD(&child->children);
    list_add_tail(&child->sibling, &parent->children);
    return child;
}

int vfs_find(const char *path, vfs_dentry_t **result) {
    if (!path || !result || path[0] != '/')
        return -EINVAL;

    vfs_dentry_t *current = vfs_root_dentry;
    char name[VFS_NAME_MAX];
    const char *cursor = path;

    if (path[1] != '\0' && strlen(path) < VFS_NAME_MAX) {
        vfs_dentry_t *flat = vfs_dentry_child(current, path);
        if (flat) {
            *result = flat;
            return 0;
        }
    }

    while (*cursor) {
        while (*cursor == '/')
            cursor++;
        if (!*cursor)
            break;

        size_t length = 0;
        while (cursor[length] && cursor[length] != '/')
            length++;
        if (length >= VFS_NAME_MAX)
            return -ENAMETOOLONG;

        memcpy((uint8_t *)name, (uint8_t *)cursor, length);
        name[length] = '\0';
        cursor += length;

        if (current->inode->mode != VFS_MODE_DIR)
            return -ENOTDIR;

        if (strcmp(name, ".") == 0)
            continue;

        if (strcmp(name, "..") == 0) {
            if (current->parent)
                current = current->parent;
            continue;
        }

        vfs_dentry_t *next = vfs_dentry_child(current, name);
        if (!next)
            return -ENOENT;

        while (next->mounted)
            next = next->mounted;

        current = next;
    }

    *result = current;
    return 0;
}

filesystem_t *vfs_find_fs(char *name) {
    filesystem_t *fs = registered_filesystems;
    while (fs != NULL) {
        if (strcmp(fs->name, name) == 0)
            return fs;
        fs = fs->next;
    }
    return NULL;
}

int vfs_mount(void *dev, char *target, char *fs_type, uint64_t flags) {
    filesystem_t *target_fs = vfs_find_fs(fs_type);
    if (!target_fs)
        return ENOENT;

    vfs_inode_t *target_inode = target_fs->mount(dev, flags);
    if (!target_inode)
        return ESRMNT;

    if (strcmp(target, "/") == 0) {
        root_inode = target_inode;
        vfs_root_dentry = (vfs_dentry_t *)kmalloc(sizeof(vfs_dentry_t));
        strncpy(vfs_root_dentry->name, "/", 1);
        vfs_root_dentry->inode = target_inode;
        vfs_root_dentry->mounted = NULL;
        vfs_root_dentry->parent = vfs_root_dentry;
        INIT_LIST_HEAD(&vfs_root_dentry->children);
        INIT_LIST_HEAD(&vfs_root_dentry->sibling);
    } else {
        vfs_dentry_t *target_dentry;
        vfs_find(target, &target_dentry);
        if (!target_dentry) {
            kfree(target_inode);
            return ESRMNT;
        }

        target_dentry->mounted = target_dentry;
    }

    return 0;
}

void vfs_register_fs(filesystem_t *fs) {
    if (!fs) {
        log(LOG_ERR, "Incorrect FS structure");
        return;
    }

    filesystem_t *curr = registered_filesystems;
    while (curr != NULL) {
        if (strcmp(fs->name, curr->name) == 0) {
            log(LOG_ERR, "Filesystem name \"%s\" is already taken", fs->name);
            return;
        }
        curr = curr->next;
    }

    fs->next = registered_filesystems;
    registered_filesystems = fs;
}

int vfs_delete(int fd, vfs_file_t **fd_table) {
    if (!fd_table)
        return -1;

    vfs_file_t *file = fd_table[fd];
    if (!file)
        return -1;

    vfs_rw_args_t args = {
        .inode = file->inode,
    };
    int del_stat = file->inode->ops->delete(args);
    if (del_stat != 0)
        return del_stat;

    kfree(file);
    return 0;
}

void vfs_init() {
    extern tmpfs_dir_t *tmpfs_root;

    root_inode = (vfs_inode_t *)kmalloc(sizeof(vfs_inode_t));
    if (!root_inode)
        panic("VFS: kmalloc error", 0, 0);

    vfs_setup_inode(root_inode);
    root_inode->id = 1;
    root_inode->mode = VFS_MODE_DIR;
    root_inode->size = 0;
    root_inode->ops = &tmpfs_inode_ops;
    root_inode->private_data = (void *)tmpfs_root;

    vfs_root_dentry = (vfs_dentry_t *)kmalloc(sizeof(vfs_dentry_t));
    if (!vfs_root_dentry)
        panic("VFS: kmalloc error", 0, 0);

    strncpy(vfs_root_dentry->name, "/", 1);
    vfs_root_dentry->inode = root_inode;
    vfs_root_dentry->mounted = NULL;
    vfs_root_dentry->parent = vfs_root_dentry;
    INIT_LIST_HEAD(&vfs_root_dentry->children);
    INIT_LIST_HEAD(&vfs_root_dentry->sibling);
}

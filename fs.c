#include "fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char disk[MAX_BLOCKS][BLOCK_SIZE];
static Superblock sb;
static Inode inodes[MAX_BLOCKS];
static uint8_t block_bitmap[MAX_BLOCKS];
static OpenFile open_files[MAX_OPEN_FILES];

static char *blk(int32_t bno) { return disk[bno]; }

static int32_t alloc_block(void) {
    for (int i = sb.data_start; i < MAX_BLOCKS; i++) {
        if (!block_bitmap[i]) {
            block_bitmap[i] = 1;
            memset(disk[i], 0, BLOCK_SIZE);
            sb.free_blocks--;
            return i;
        }
    }
    return -1;
}

static void free_block(int32_t bno) {
    if (bno < 0 || bno >= MAX_BLOCKS) return;
    block_bitmap[bno] = 0;
    sb.free_blocks++;
}

static int32_t alloc_inode(void) {
    for (int i = 0; i < sb.max_inodes; i++) {
        if (inodes[i].type == FT_FREE) return i;
    }
    return -1;
}

static int32_t file_block(Inode *in, int32_t idx, int allocate) {
    if (idx < DIRECT_BLOCKS) {
        if (in->direct[idx] == -1 && allocate) {
            int32_t b = alloc_block();
            if (b < 0) return -1;
            in->direct[idx] = b;
        }
        return in->direct[idx];
    }
    idx -= DIRECT_BLOCKS;
    if (in->indirect == -1) {
        if (!allocate) return -1;
        int32_t ib = alloc_block();
        if (ib < 0) return -1;
        int32_t *ptrs = (int32_t *)blk(ib);
        for (int i = 0; i < INDIRECT_REFS; i++) ptrs[i] = -1;
        in->indirect = ib;
    }
    int32_t *ptrs = (int32_t *)blk(in->indirect);
    if (ptrs[idx] == -1 && allocate) {
        int32_t b = alloc_block();
        if (b < 0) return -1;
        ptrs[idx] = b;
    }
    return ptrs[idx];
}

static int dir_find(const char *name, int32_t *ino_out) {
    Inode *root = &inodes[0];
    int cap = root->size / sizeof(DirEntry);
    for (int i = 0; i < cap; i++) {
        DirEntry e;
        int32_t bno = file_block(root, (i * sizeof(DirEntry)) / BLOCK_SIZE, 0);
        if (bno >= 0) {
            memcpy(&e, blk(bno) + ((i * sizeof(DirEntry)) % BLOCK_SIZE), sizeof(DirEntry));
            if (e.inode_num != -1 && strncmp(e.name, name, MAX_FILENAME) == 0) {
                if (ino_out) *ino_out = e.inode_num;
                return i;
            }
        }
    }
    return -1;
}

static int dir_add(const char *name, int32_t ino) {
    Inode *root = &inodes[0];
    int cap = root->size / sizeof(DirEntry);
    DirEntry e;
    strncpy(e.name, name, MAX_FILENAME - 1);
    e.name[MAX_FILENAME - 1] = '\0';
    e.inode_num = ino;

    int32_t bno = file_block(root, (cap * sizeof(DirEntry)) / BLOCK_SIZE, 1);
    if (bno < 0) return -1;
    memcpy(blk(bno) + ((cap * sizeof(DirEntry)) % BLOCK_SIZE), &e, sizeof(DirEntry));
    root->size += sizeof(DirEntry);
    return 0;
}

void fs_mkfs(int n) {
    memset(disk, 0, sizeof(disk));
    memset(inodes, 0, sizeof(inodes));
    memset(block_bitmap, 0, sizeof(block_bitmap));
    memset(open_files, 0, sizeof(open_files));

    int32_t inode_blocks = (n * sizeof(Inode) + BLOCK_SIZE - 1) / BLOCK_SIZE;
    sb.max_inodes = n;
    sb.data_start = 1 + inode_blocks;
    sb.free_blocks = MAX_BLOCKS - sb.data_start;

    for (int i = 0; i < sb.data_start; i++) block_bitmap[i] = 1;
    for (int i = 0; i < n; i++) {
        inodes[i].type = FT_FREE;
        inodes[i].indirect = -1;
        for (int j = 0; j < DIRECT_BLOCKS; j++) inodes[i].direct[j] = -1;
    }

    inodes[0].type = FT_DIR;
    inodes[0].nlink = 1;
    inodes[0].size = 0;
    printf("mkfs: ФС створена (%d дескрипторів)\n", n);
}

void fs_ls(void) {
    Inode *root = &inodes[0];
    int cap = root->size / sizeof(DirEntry);
    for (int i = 0; i < cap; i++) {
        DirEntry e;
        int32_t bno = file_block(root, (i * sizeof(DirEntry)) / BLOCK_SIZE, 0);
        if (bno >= 0) {
            memcpy(&e, blk(bno) + ((i * sizeof(DirEntry)) % BLOCK_SIZE), sizeof(DirEntry));
            if (e.inode_num != -1) {
                printf("%s => id=%d, type=%s, size=%d\n", e.name, e.inode_num, 
                       inodes[e.inode_num].type == FT_DIR ? "dir" : "reg", inodes[e.inode_num].size);
            }
        }
    }
}

int fs_create(const char *name) {
    if (dir_find(name, NULL) >= 0) return -1;
    int32_t ino = alloc_inode();
    if (ino < 0) return -1;

    inodes[ino].type = FT_REG;
    inodes[ino].nlink = 1;
    inodes[ino].size = 0;
    inodes[ino].indirect = -1;
    for (int i = 0; i < DIRECT_BLOCKS; i++) inodes[ino].direct[i] = -1;
    
    dir_add(name, ino);
    return 0;
}

int fs_open(const char *name) {
    int32_t ino;
    if (dir_find(name, &ino) < 0) return -1;
    for (int i = 0; i < MAX_OPEN_FILES; i++) {
        if (!open_files[i].in_use) {
            open_files[i].in_use = 1;
            open_files[i].inode_num = ino;
            open_files[i].offset = 0;
            printf("fd = %d\n", i);
            return i;
        }
    }
    return -1;
}

int fs_close(int fd) {
    if (fd < 0 || fd >= MAX_OPEN_FILES || !open_files[fd].in_use) return -1;
    open_files[fd].in_use = 0;
    return 0;
}

int fs_write(int fd, int32_t size, const char *data) {
    OpenFile *of = &open_files[fd];
    Inode *in = &inodes[of->inode_num];
    int32_t done = 0;

    while (done < size) {
        int32_t blk_idx = (of->offset + done) / BLOCK_SIZE;
        int32_t blk_off = (of->offset + done) % BLOCK_SIZE;
        int32_t can = BLOCK_SIZE - blk_off;
        if (can > size - done) can = size - done;

        int32_t bno = file_block(in, blk_idx, 1);
        memcpy(blk(bno) + blk_off, data + done, can);
        done += can;
    }
    of->offset += done;
    if (of->offset > in->size) in->size = of->offset;
    return done;
}

int fs_read(int fd, int32_t size, char *buf) {
    OpenFile *of = &open_files[fd];
    Inode *in = &inodes[of->inode_num];
    if (of->offset >= in->size) return 0;
    if (of->offset + size > in->size) size = in->size - of->offset;

    int32_t done = 0;
    while (done < size) {
        int32_t blk_idx = (of->offset + done) / BLOCK_SIZE;
        int32_t blk_off = (of->offset + done) % BLOCK_SIZE;
        int32_t can = BLOCK_SIZE - blk_off;
        if (can > size - done) can = size - done;

        int32_t bno = file_block(in, blk_idx, 0);
        if (bno < 0) memset(buf + done, 0, can);
        else memcpy(buf + done, blk(bno) + blk_off, can);
        done += can;
    }
    of->offset += done;
    return done;
}

int fs_seek(int fd, int32_t offset) {
    open_files[fd].offset = offset;
    return 0;
}

void fs_stat(const char *name) {
    int32_t ino;
    if (dir_find(name, &ino) < 0) return;
    Inode *in = &inodes[ino];
    int nblocks = 0;
    for (int i = 0; i < DIRECT_BLOCKS; i++) if (in->direct[i] != -1) nblocks++;
    if (in->indirect != -1) nblocks++;
    printf("id=%d, type=%s, nlink=%d, size=%d, nblocks=%d\n", 
           ino, in->type == FT_DIR ? "dir" : "reg", in->nlink, in->size, nblocks);
}

int fs_link(const char *name1, const char *name2) {
    int32_t ino;
    if (dir_find(name1, &ino) < 0 || dir_find(name2, NULL) >= 0) return -1;
    dir_add(name2, ino);
    inodes[ino].nlink++;
    return 0;
}

int fs_unlink(const char *name) {
    Inode *root = &inodes[0];
    int cap = root->size / sizeof(DirEntry);
    for (int i = 0; i < cap; i++) {
        DirEntry e;
        int32_t bno = file_block(root, (i * sizeof(DirEntry)) / BLOCK_SIZE, 0);
        memcpy(&e, blk(bno) + ((i * sizeof(DirEntry)) % BLOCK_SIZE), sizeof(DirEntry));
        if (e.inode_num != -1 && strcmp(e.name, name) == 0) {
            int32_t ino = e.inode_num;
            e.inode_num = -1;
            memcpy(blk(bno) + ((i * sizeof(DirEntry)) % BLOCK_SIZE), &e, sizeof(DirEntry));
            inodes[ino].nlink--;
            return 0;
        }
    }
    return -1;
}

int fs_truncate(const char *name, int32_t new_size) {
    int32_t ino;
    if (dir_find(name, &ino) < 0) return -1;
    inodes[ino].size = new_size;
    return 0;
}
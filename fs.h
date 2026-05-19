#ifndef FS_H
#define FS_H

#include <stdint.h>

#define BLOCK_SIZE 128
#define MAX_BLOCKS 1024
#define MAX_OPEN_FILES 16
#define MAX_FILENAME 16
#define DIRECT_BLOCKS 5
#define INDIRECT_REFS (BLOCK_SIZE / sizeof(int32_t))

typedef enum { FT_FREE = 0, FT_REG = 1, FT_DIR = 2 } FileType;

typedef struct {
    uint32_t magic;
    int32_t max_inodes;
    int32_t inode_blocks;
    int32_t data_start;
    int32_t total_blocks;
    int32_t free_blocks;
} Superblock;

typedef struct {
    FileType type;
    int32_t nlink;
    int32_t size;
    int32_t direct[DIRECT_BLOCKS];
    int32_t indirect;
} Inode;

typedef struct {
    char name[MAX_FILENAME];
    int32_t inode_num;
} DirEntry;

typedef struct {
    int in_use;
    int32_t inode_num;
    int32_t offset;
} OpenFile;

void fs_mkfs(int n);
void fs_stat(const char *name);
void fs_ls(void);
int fs_create(const char *name);
int fs_open(const char *name);
int fs_close(int fd);
int fs_seek(int fd, int32_t offset);
int fs_read(int fd, int32_t size, char *buf);
int fs_write(int fd, int32_t size, const char *data);
int fs_link(const char *name1, const char *name2);
int fs_unlink(const char *name);
int fs_truncate(const char *name, int32_t new_size);

#endif
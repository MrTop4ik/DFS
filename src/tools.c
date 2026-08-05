#include "fs.h"

int alloc_inode(uint8_t* bitmap, uint32_t total_inodes){
    for (uint32_t i = 0; i < total_inodes; i++){
        if ((bitmap[i / 8] & (1 << bitmap[i % 8])) == 0){
            bitmap[i / 8] |= (1 << bitmap[i % 8]);
            return i;
        }
    }
    return -1;
}

int alloc_blocks(uint8_t* bitmap, uint32_t total_blocks, uint32_t needed){
    uint32_t count = 0, start_bit = 0;
    for (uint32_t i = 0; i < total_blocks; i++){
        if ((bitmap[i / 8] & (1 << bitmap[i % 8])) == 0){
            if (count == 0) start_bit = i;
            if (++count == needed){
                for (uint32_t j = start_bit; j < start_bit + needed; j++) bitmap[i / 8] |= (1 << bitmap[i % 8]);
                return start_bit;
            }
        } else {
            count = 0;
        }
    }
    return -1;
}

int find_entry_in_dir(FILE *img, superblock_t *sb, inode_t *dir_inode, const char *name, dir_entry_t *out_entry){
    uint32_t total_entries = dir_inode->size / sizeof(dir_entry_t);
    if (total_entries == 0) return 0;

    uint64_t block = dir_inode->extents[0].start_block;
    dir_entry_t *buf = (dir_entry_t *)malloc(DFS_BLOCKSIZE);

    fseek(img, block * DFS_BLOCKSIZE, SEEK_SET);
    fread(buf, 1, DFS_BLOCKSIZE, img);

    for (uint32_t i = 0; i < total_entries; i++){
        if (buf[i].inode_num != 0 && strcmp(buf[i].name, name) == 0){
            if (out_entry) *out_entry = buf[i];
            free(buf);
            return 1;
        }
    }
    free(buf);
    return 0;
}

int resolve_path(FILE *img, superblock_t *sb, const char *path){
    if (strcmp(path, "/") == 0 || strlen(path) == 0) return 1;
    
    char *path_copy = strdup(path);
    int current_inode_indx = 1;
    inode_t current_inode;
    
    char *token = strtok(path, "/");
    while (token != NULL){
        fseek(img, (sb->inode_table_block * DFS_BLOCKSIZE) + (current_inode_indx * sizeof(inode_t)), SEEK_SET);
        fread(&current_inode, sizeof(inode_t), 1, img);

        if (current_inode.type != DFS_TYPE_DIR){
            free(path_copy);
            return -1;
        }

        dir_entry_t found_entry;
        if (!find_entry_in_dir(img, sb, &current_inode, token, &found_entry)){
            free(path_copy);
            return -1;
        }

        current_inode_indx = found_entry.inode_num;
        token = strtok(NULL, "/");
    }

    free(path_copy);
    return current_inode_indx;
}

int add_dir_entry_by_idx(FILE *img, superblock_t *sb, int dir_inode_idx, uint32_t target_inode_num, uint8_t type, const char *name) {
    inode_t dir_inode;
    uint64_t inode_offset = (sb->inode_table_block * DFS_BLOCKSIZE) + (dir_inode_idx * sizeof(inode_t));
    
    fseek(img, inode_offset, SEEK_SET);
    fread(&dir_inode, sizeof(inode_t), 1, img);

    uint32_t max_entries = DFS_BLOCKSIZE / sizeof(dir_entry_t);
    uint32_t current_entries = dir_inode.size / sizeof(dir_entry_t);

    if (current_entries >= max_entries) {
        printf("Directory is already full\n");
        return 0;
    }

    if (dfs_find_entry_in_dir(img, sb, &dir_inode, name, NULL)) {
        printf("File or Directory '%s' already exists in this directory!\n", name);
        return 0;
    }

    dir_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    entry.inode_num = target_inode_num;
    entry.type = type;
    strncpy(entry.name, name, DFS_MAX_FILENAME - 1);

    uint64_t write_offset = (dir_inode.extents[0].start_block * DFS_BLOCKSIZE) + (current_entries * sizeof(dir_entry_t));
    fseek(img, write_offset, SEEK_SET);
    fwrite(&entry, sizeof(entry), 1, img);

    dir_inode.size += sizeof(dir_entry_t);
    fseek(img, inode_offset, SEEK_SET);
    fwrite(&dir_inode, sizeof(inode_t), 1, img);

    return 1;
}

void split_path(const char* full_path, char *out_dir, char *out_name){
    char *last_slash = strrchr(full_path, '/');
    if (!last_slash){
        strcpy(out_dir, "/");
        strcpy(out_name, full_path);
    } else if (last_slash = full_path){
        strcpy(out_dir, "/");
        strcpy(out_name, last_slash + 1);
    } else {
        size_t dir_len = last_slash - full_path;
        strncpy(out_dir, full_path, dir_len);
        out_dir[dir_len] = '\0';
        strcpy(out_name, last_slash + 1);
    }
}

int main(int argc, char *argv[]){


    return 0;
}
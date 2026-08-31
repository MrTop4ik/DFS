#include "fs.h"

int alloc_inode(uint8_t* bitmap, uint32_t total_inodes){
    for (uint32_t i = 0; i < total_inodes; i++){
        if ((bitmap[i / 8] & (1 << (i % 8))) == 0){
            bitmap[i / 8] |= (1 << (i % 8));
            return i;
        }
    }
    return -1;
}

void free_by_bitmap(uint8_t* bitmap, uint32_t bit){
    bitmap[bit / 8] &= ~(1 << (bit % 8));
}

int alloc_blocks(uint8_t* bitmap, uint32_t total_blocks, uint32_t needed){
    uint32_t count = 0, start_bit = 0;
    for (uint32_t i = 0; i < total_blocks; i++){
        if ((bitmap[i / 8] & (1 << (i % 8))) == 0){
            if (count == 0) start_bit = i;
            if (++count == needed){
                for (uint32_t j = start_bit; j < start_bit + needed; j++) bitmap[i / 8] |= (1 << (i % 8));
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

    uint64_t block = dir_inode->extent.start_block;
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

int resolve_path(FILE *img, superblock_t *sb, char *path){
    if (strcmp(path, "/") == 0 || strlen(path) == 0) return 1;
    
    char *path_copy = strdup(path);
    int current_inode_indx = 1;
    inode_t current_inode;
    
    char *token = strtok(path_copy, "/");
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

    if (find_entry_in_dir(img, sb, &dir_inode, name, NULL)) {
        printf("File or Directory '%s' already exists in this directory!\n", name);
        return 0;
    }

    dir_entry_t entry;
    memset(&entry, 0, sizeof(entry));
    entry.inode_num = target_inode_num;
    entry.type = type;
    strncpy(entry.name, name, DFS_MAX_FILENAME - 1);

    uint64_t write_offset = (dir_inode.extent.start_block * DFS_BLOCKSIZE) + (current_entries * sizeof(dir_entry_t));
    fseek(img, write_offset, SEEK_SET);
    fwrite(&entry, sizeof(entry), 1, img);

    dir_inode.size += sizeof(dir_entry_t);
    fseek(img, inode_offset, SEEK_SET);
    fwrite(&dir_inode, sizeof(inode_t), 1, img);

    return 1;
}

void split_path(const char* full_path, char *out_dir, char *out_name){
    const char *last_slash = strrchr(full_path, '/');
    if (!last_slash){
        strcpy(out_dir, "/");
        strcpy(out_name, full_path);
    } else if (last_slash == full_path){
        strcpy(out_dir, "/");
        strcpy(out_name, last_slash + 1);
    } else {
        size_t dir_len = last_slash - full_path;
        strncpy(out_dir, full_path, dir_len);
        out_dir[dir_len] = '\0';
        strcpy(out_name, last_slash + 1);
    }
}

void remove_dir_entries(FILE *img, superblock_t *sb, uint8_t *inode_bitmap, uint8_t *block_bitmap, uint32_t inode_num){
    inode_t dir_inode;
    fseek(img, (sb->inode_table_block * DFS_BLOCKSIZE) + (sizeof(inode_t) * inode_num), SEEK_SET);
    fread(&dir_inode, sizeof(inode_t), 1, img);

    uint32_t total_entries = dir_inode.size / sizeof(dir_entry_t);

    inode_t inode;
    dir_entry_t *dir_entries = malloc(DFS_BLOCKSIZE);

    fseek(img, dir_inode.extent.start_block * DFS_BLOCKSIZE, SEEK_SET);
    fread(dir_entries, 1, DFS_BLOCKSIZE, img);
    
    for (int i = 0; i < total_entries; i++){
        fseek(img, (sb->inode_table_block * DFS_BLOCKSIZE) + (dir_entries[i].inode_num * sizeof(inode_t)), SEEK_SET);
        fread(&inode, sizeof(inode_t), 1, img);
        
        free_by_bitmap(inode_bitmap, dir_entries[i].inode_num);
        for (int j = 0; j < inode.extent.length; j++) free_by_bitmap(block_bitmap, inode.extent.start_block + j - 36);

        if (dir_entries[i].type == DFS_TYPE_DIR) remove_dir_entries(img, sb, inode_bitmap, block_bitmap, dir_entries[i].inode_num);
    }

    fseek(img, sb->inode_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(inode_bitmap, 1, DFS_BLOCKSIZE, img);

    fseek(img, sb->block_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(block_bitmap, 1, DFS_BLOCKSIZE, img);
}

int main(int argc, char *argv[]){
    if (argc < 4){
        printf("Usage:\n");
        printf("    %s    <img_path>    add     <host_path> <path>\n", argv[0]);
        printf("    %s    <img_path>    mkdir   <path>\n", argv[0]);
        printf("    %s    <img_path>    ls      <path>\n", argv[0]);
        printf("    %s    <img_path>    rm      <path>\n", argv[0]);
        printf("    %s    <img_path>    mv      <path_from> <path_to>\n", argv[0]);
        return 1;
    }

    char *img_path = argv[1];
    char *cmd = argv[2];

    FILE *img = fopen(img_path, "r+b");
    if (!img){
        printf("Could not open image file\n");
        return 1;
    }

    superblock_t sb;
    fseek(img, DFS_BLOCKSIZE, SEEK_SET);
    fread(&sb, sizeof(superblock_t), 1, img);

    if (sb.magic != DFS_MAGIC){
        printf("Invalid DFS Signature\n");
        fclose(img);
        return 1;
    }

    uint8_t *inode_bitmap = malloc(DFS_BLOCKSIZE);
    uint8_t *block_bitmap = malloc(DFS_BLOCKSIZE);

    fseek(img, sb.inode_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fread(inode_bitmap, 1, DFS_BLOCKSIZE, img);

    fseek(img, sb.block_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fread(block_bitmap, 1, DFS_BLOCKSIZE, img);

    if (strcmp(cmd, "add") == 0 && argc == 5){
        char *host_path = argv[3];
        char *dfs_path = argv[4];

        char target_dir[256], target_name[DFS_MAX_FILENAME];
        split_path(dfs_path, target_dir, target_name);

        int dir_inode_index = resolve_path(img, &sb, target_dir);
        if (dir_inode_index == -1){
            printf("Parent directory '%s' not found\n", target_dir);
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        FILE *host_file = fopen(host_path, "rb");
        if (!host_file){
            printf("Could not open host file\n");
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        fseek(host_file, 0, SEEK_END);
        long file_size = ftell(host_file);
        fseek(host_file, 0, SEEK_SET);

        uint32_t blocks_needed = (file_size + DFS_BLOCKSIZE - 1) / DFS_BLOCKSIZE;
        uint8_t *file_buf = calloc(blocks_needed, DFS_BLOCKSIZE);

        fread(file_buf, 1, file_size, host_file);
        fclose(host_file);

        int new_inode_indx = alloc_inode(inode_bitmap, sb.total_inodes);
        uint32_t data_blocks_count = sb.total_blocks - sb.data_blocks_start;
        int new_block_indx = alloc_blocks(block_bitmap, data_blocks_count, blocks_needed);

        if (new_block_indx == -1 || new_inode_indx == -1){
            printf("Not enough space on disk\n");
            free(file_buf); free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        uint64_t block = sb.data_blocks_start + new_block_indx;
        fseek(img, block * DFS_BLOCKSIZE, SEEK_SET);
        fwrite(file_buf, 1, blocks_needed * DFS_BLOCKSIZE, img);
        free(file_buf);

        inode_t file_inode;
        memset(&file_inode, 0, sizeof(inode_t));

        file_inode.inode_num = new_inode_indx;
        file_inode.size = file_size;
        file_inode.type = DFS_TYPE_FILE;
        file_inode.links_count = 1;
        file_inode.extent.logical_block = 0;
        file_inode.extent.length = blocks_needed;
        file_inode.extent.start_block = block;

        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (new_inode_indx * sizeof(inode_t)), SEEK_SET);
        fwrite(&file_inode, sizeof(inode_t), 1, img);

        if (add_dir_entry_by_idx(img, &sb, dir_inode_index, new_inode_indx, DFS_TYPE_FILE, target_name)){
            sb.free_blocks -= blocks_needed;
            sb.free_inodes--;
            printf("File successfully added: %s -> Inode %d, Block %lu\n", dfs_path, new_inode_indx, block);
        }

    } else if (strcmp(cmd, "mkdir") == 0 && argc == 4){
        char *dir_path = argv[3];

        char target_dir[256], target_name[DFS_MAX_FILENAME];
        split_path(dir_path, target_dir, target_name);

        int dir_inode_index = resolve_path(img, &sb, target_dir);
        if (dir_inode_index == -1){
            printf("Parent directory '%s' not found\n", target_dir);
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        int new_inode_indx = alloc_inode(inode_bitmap, sb.total_inodes);
        uint32_t data_blocks_count = sb.total_blocks - sb.data_blocks_start;
        int new_block_indx = alloc_blocks(block_bitmap, data_blocks_count, 1);

        if (new_block_indx == -1 || new_inode_indx == -1){
            printf("Not enough space on disk\n");
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        uint64_t block = sb.data_blocks_start + new_block_indx;

        inode_t dir_inode;
        memset(&dir_inode, 0, sizeof(inode_t));

        dir_inode.inode_num = new_inode_indx;
        dir_inode.size = 0;
        dir_inode.type = DFS_TYPE_DIR;
        dir_inode.links_count = 1;
        dir_inode.extent.logical_block = 0;
        dir_inode.extent.length = 1;
        dir_inode.extent.start_block = block;

        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (new_inode_indx * sizeof(inode_t)), SEEK_SET);
        fwrite(&dir_inode, sizeof(inode_t), 1, img);

        if (add_dir_entry_by_idx(img, &sb, dir_inode_index, new_inode_indx, DFS_TYPE_DIR, target_name)){
            sb.free_blocks--;
            sb.free_inodes--;
            printf("Directory successfully added: %s -> Inode %d, Block %lu\n", dir_path, new_inode_indx, block);
        }
    } else if (strcmp(argv[2], "ls") == 0 && argc == 4){
        char *dir_path = argv[3];
        
        uint32_t dir_inode_indx = resolve_path(img, &sb, dir_path);
        
        if (dir_inode_indx == -1){
            printf("Directory '%s' not found\n", dir_path);
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }
        
        inode_t dir_inode;
        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (dir_inode_indx * sizeof(inode_t)), SEEK_SET);
        fread(&dir_inode, sizeof(inode_t), 1, img);
        
        uint32_t total_entries = dir_inode.size / sizeof(dir_entry_t);
        printf("Contents of inode %d (Entries: %u, Size: %u bytes):\n", dir_inode_indx, total_entries, (uint32_t)dir_inode.size);
        printf("-------------------------------------\n");
        printf("%-20s %-10s %-10s\n", "Name", "Type", "Inode");
        printf("-------------------------------------\n");

        if (total_entries == 0){
            printf("(directory is empty)\n");
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 0;
        }
        
        dir_entry_t *buf = malloc(DFS_BLOCKSIZE);
        
        fseek(img, dir_inode.extent.start_block * DFS_BLOCKSIZE, SEEK_SET);
        fread(buf, 1, DFS_BLOCKSIZE, img);
        
        for (int i = 0; i < total_entries; i++){
            if (buf[i].inode_num != 0) {
                const char *type_str = (buf[i].type == DFS_TYPE_DIR) ? "DIR" : "FILE";
                printf("%-20s %-10s %-10d\n", buf[i].name, type_str, buf[i].inode_num);
            }
        }
    } else if (strcmp(argv[2], "rm") == 0 && argc == 4){
        char *path = argv[3];

        char target_dir[256], target_name[DFS_MAX_FILENAME];
        split_path(path, target_dir, target_name);

        uint32_t dir_inode_indx = resolve_path(img, &sb, target_dir);
        
        if (dir_inode_indx == -1){
            printf("Directory '%s' not found\n", path);
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        inode_t dir_inode;
        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (dir_inode_indx * sizeof(inode_t)), SEEK_SET);
        fread(&dir_inode, sizeof(inode_t), 1, img);

        uint32_t total_entries = dir_inode.size / sizeof(dir_entry_t);

        dir_entry_t *dir_entries = malloc(DFS_BLOCKSIZE);
        
        fseek(img, dir_inode.extent.start_block * DFS_BLOCKSIZE, SEEK_SET);
        fread(dir_entries, 1, DFS_BLOCKSIZE, img);

        for (int i = 0; i < total_entries; i++){
            if (strcmp(dir_entries[i].name, target_name) == 0){
                inode_t inode;
                fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (sizeof(inode_t) * dir_entries[i].inode_num), SEEK_SET);
                fread(&inode, sizeof(inode_t), 1, img);

                free_by_bitmap(inode_bitmap, dir_entries[i].inode_num);
                for (int j = 0; j < inode.extent.length; j++) free_by_bitmap(block_bitmap, inode.extent.start_block + j - 36);
                if (dir_entries[i].type == DFS_TYPE_DIR) remove_dir_entries(img, &sb, inode_bitmap, block_bitmap, dir_entries[i].inode_num);
                
                dir_inode.size -= sizeof(dir_entry_t);
                if (i + 1 == total_entries) break;
                memcpy(&dir_entries[i], &dir_entries[total_entries - 1], sizeof(dir_entry_t));
                break;
            }
        }

        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (dir_inode_indx * sizeof(inode_t)), SEEK_SET);
        fwrite(&dir_inode, sizeof(inode_t), 1, img);

        fseek(img, dir_inode.extent.start_block * DFS_BLOCKSIZE, SEEK_SET);
        fwrite(dir_entries, 1, DFS_BLOCKSIZE, img);

        free(dir_entries);

        printf("'%s' successfully removed\n", path);

    } else if (strcmp(argv[2], "mv") == 0 && argc == 5){
        char *path_from = argv[3];
        char *path_to = argv[4];

        if (strcmp(path_from, path_to) == 0) return 1;

        char target_dir[256], target_name[DFS_MAX_FILENAME];
        split_path(path_from, target_dir, target_name);

        uint32_t dir_inode_indx = resolve_path(img, &sb, target_dir);
        
        if (dir_inode_indx == -1){
            printf("Directory '%s' not found\n", path_from);
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        inode_t dir_inode;
        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (dir_inode_indx * sizeof(inode_t)), SEEK_SET);
        fread(&dir_inode, sizeof(inode_t), 1, img);

        uint32_t total_entries = dir_inode.size / sizeof(dir_entry_t);

        dir_entry_t *dir_entries = malloc(DFS_BLOCKSIZE);
        
        fseek(img, dir_inode.extent.start_block * DFS_BLOCKSIZE, SEEK_SET);
        fread(dir_entries, 1, DFS_BLOCKSIZE, img);

        dir_entry_t entry;

        for (int i = 0; i < total_entries; i++){
            if (strcmp(dir_entries[i].name, target_name) == 0){
                entry = dir_entries[i];
                dir_inode.size -= sizeof(dir_entry_t);
                if (i + 1 == total_entries) break;
                memcpy(&dir_entries[i], &dir_entries[total_entries - 1], sizeof(dir_entry_t));
                break;
            }
        }

        fseek(img, (sb.inode_table_block * DFS_BLOCKSIZE) + (dir_inode_indx * sizeof(inode_t)), SEEK_SET);
        fwrite(&dir_inode, sizeof(inode_t), 1, img);

        fseek(img, dir_inode.extent.start_block * DFS_BLOCKSIZE, SEEK_SET);
        fwrite(dir_entries, 1, DFS_BLOCKSIZE, img);

        dir_inode_indx = resolve_path(img, &sb, path_to);
        
        if (dir_inode_indx == -1){
            printf("Directory '%s' not found\n", path_from);
            free(inode_bitmap); free(block_bitmap); fclose(img);
            return 1;
        }

        add_dir_entry_by_idx(img, &sb, dir_inode_indx, entry.inode_num, entry.type, entry.name);

        free(dir_entries);

        printf("Successfully moved '%s' to '%s'\n", path_from, path_to);

    } else {
        printf("Usage:\n");
        printf("    %s    <img_path>    add     <host_path> <path>\n", argv[0]);
        printf("    %s    <img_path>    mkdir   <path>\n", argv[0]);
        printf("    %s    <img_path>    ls      <path>\n", argv[0]);
        printf("    %s    <img_path>    rm      <path>\n", argv[0]);
        printf("    %s    <img_path>    mv      <path_from> <path_to>\n", argv[0]);
        free(inode_bitmap);
        free(block_bitmap);
        fclose(img);
        return 1;
    }

    fseek(img, DFS_BLOCKSIZE, SEEK_SET);
    fwrite(&sb, sizeof(sb), 1, img);

    fseek(img, sb.inode_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(inode_bitmap, 1, DFS_BLOCKSIZE, img);

    fseek(img, sb.block_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(block_bitmap, 1, DFS_BLOCKSIZE, img);

    free(inode_bitmap);
    free(block_bitmap);
    fclose(img);

    return 0;
}
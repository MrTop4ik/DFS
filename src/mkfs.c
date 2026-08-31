#include "fs.h"

int main(int argc, char *argv[]){
    if (argc < 3){
        printf("Usage: %s <image_name> <size_in_mb>\n", argv[0]);
        return 1;
    }

    char *filename = argv[1];
    int size_mb = atoi(argv[2]);
    if (size_mb <= 0){
        printf("Invalid image size\n");
        return 1;
    }
    
    uint32_t total_blocks = (size_mb * 1024 * 1024) / DFS_BLOCKSIZE;
    uint32_t total_inodes = 1024;
    uint32_t inode_blocks = (total_inodes * sizeof(inode_t)) / DFS_BLOCKSIZE;

    uint32_t boot_block = 0;
    uint32_t superblock_block = 1;
    uint32_t inode_bitmap_block = 2;
    uint32_t block_bitmap_block = 3;
    uint32_t inode_table_block = 4;
    
    uint32_t data_blocks_start = inode_table_block + inode_blocks;
    uint32_t data_blocks_count = total_blocks - data_blocks_start;

    FILE *img = fopen(filename, "wb");
    if (!img){
        perror("Could not open image file\n");
        return 1;
    }

    uint8_t *zero_block = calloc(1, DFS_BLOCKSIZE);
    for (int i = 0; i < total_blocks; i++) fwrite(zero_block, 1, DFS_BLOCKSIZE, img);


    superblock_t sb;
    memset(&sb, 0, sizeof(superblock_t));

    sb.magic = DFS_MAGIC;
    sb.block_size = DFS_BLOCKSIZE;
    sb.total_blocks = total_blocks;
    sb.total_inodes = total_inodes;
    sb.free_blocks = data_blocks_count - 1;
    sb.free_inodes = total_inodes - 2;
    sb.block_bitmap_block = block_bitmap_block;
    sb.inode_bitmap_block = inode_bitmap_block;
    sb.inode_table_block = inode_table_block;
    sb.data_blocks_start = data_blocks_start;

    fseek(img, superblock_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(&sb, sizeof(superblock_t), 1, img);

    uint8_t inode_bitmap_init = 0x03;

    fseek(img, inode_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(&inode_bitmap_init, 1, 1, img);

    uint8_t block_bitmap_init = 0x01;

    fseek(img, block_bitmap_block * DFS_BLOCKSIZE, SEEK_SET);
    fwrite(&block_bitmap_init, 1, 1, img);

    inode_t root_inode;
    memset(&root_inode, 0, sizeof(inode_t));

    root_inode.inode_num = 1;

    root_inode.type = DFS_TYPE_DIR;
    root_inode.links_count = 1;

    root_inode.extent.logical_block = 0;
    root_inode.extent.length = 1;
    root_inode.extent.start_block = data_blocks_start;

    fseek(img, (inode_table_block * DFS_BLOCKSIZE) + sizeof(inode_t), SEEK_SET);
    fwrite(&root_inode, sizeof(inode_t), 1, img);

    free(zero_block);
    fclose(img);

    printf("DFS image created successfully\n");
}
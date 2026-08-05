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

int main(int argc, char *argv[]){
    

    return 0;
}
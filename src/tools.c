#include "fs.h"

int alloc_inode(uint8_t* bitmap, uint64_t total_blocks){
    for (uint64_t i = 0; i < total_blocks; i++){
        if ((bitmap[i / 8] & (1 << bitmap[i % 8])) == 0){
            bitmap[i / 8] |= (1 << bitmap[i % 8]);
            return i;
        }
    }
    return -1;
}

int main(int argc, char *argv[]){
    

    return 0;
}
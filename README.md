# DFS

**DFS** is a file system custom-designed for the **DestinX** operating system. Built around index nodes (`inodes`), directory trees, and `extents`.

---

## Disk Layout

Every DFS disk image is partitioned into logical blocks of exactly **4096 bytes**.

```text
+---------------------------------------------------------------------------------+

| Block 0  | Block 1    | Block 2         | Block 3        | Blocks 4..35| Blocks 36+ |
| Boot     | Superblock | Inode Bitmap    | Block Bitmap   | Inode Table | Data Blocks|
| Block    | (FS Metadata) (Free/Used     | (Free/Used     | (Array of   | (Directory/|
| (Reserved)            |  Inodes)        |  Blocks)       |  Inodes)    | File Data) |
+---------------------------------------------------------------------------------+
```

1. **Block 0 (Boot Block):** Reserved for bootloader bootstrap code (compatible with GRUB Multiboot).
2. **Block 1 (Superblock)**: Contains core metadata about disk geometry and starting blocks of all zones.
3. **Block 2 (Inode Bitmap)**: Tracks allocated and free inodes.
4. **Block 3 (Block Bitmap)**: Tracks allocated and free data blocks.
5. **Blocks 4..35 (Inode Table)**: Continuous array of fixed-size `inode` structures.
6. **Blocks 36+ (Data Blocks)**: The storage pool where file payloads and directory entry arrays reside.

---

## Architectural Core Features

* **Structure Alignment**: The size of `inode_t` is padded to exactly **128 bytes** (allowing exactly 32 inodes per 4KB block). The directory entry structure `dir_entry_t` occupies **64 bytes** (supporting up to 64 files/subfolders per directory data block).
* **Extent-Based Addressing**: Instead of classic pointer chains or block lists, DFS relies on an array of extents `[Logical Block + Length + Physical Block]`. This approach allows large contiguous files (such as ELF binaries) to be described by a single short record, preventing fragmentation.
* **Hard Links (links_count)**: File metadata is decoupled from file names. Names are stored as strings inside directory blocks, pointing to an inode index. A file is physically deleted from the disk only when the reference counter on its inode drops to zero.

---

## Compilation & Host Utilities Usage

Two distinct tools are used on the host machine to manage the file system: mkfs.dfs (formatting) and dfs-tools (modifying disk images).

### 1. Compiling Tools
```bash
gcc src/mkfs.c -o mkfs.dfs
gcc src/tools.c -o dfs-tools
```

### Creating A CLean Disk Image
To format a fresh 16 MB image (automatically initializes the root directory / at Inode 1):
```bash
./mkfs.dfs disk.img 16
```

### 3. Creating Directories Inside DFS
Supports multi-level nested path resolution out of the box:
```bash
./dfs-tools disk.img mkdir /bin
./dfs-tools disk.img mkdir /bin/init
```
### 4. Injecting Host Files into the Image
Copies a file from your host machine (e.g., a cross-compiled ELF binary named init) and embeds it into the DFS image layout at the specified path:
```bash
./dfs-tools disk.img add ./file.elf /bin/init
```
### 5. Listing Directory Contents (ls)
Prints a detailed table displaying filenames, object types, and their respective inode indexes:
```bash
./dfs-tools disk.img ls /
./dfs-tools disk.img ls /bin
```
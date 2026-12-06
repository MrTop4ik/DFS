# DFS: A Custom File System for DestinX OS

**DFS** is a file system custom-designed for the **DestinX** operating system. Built around index nodes (`inodes`), directory trees, and `extents`.

---

## Disk Layout

Every DFS disk image is partitioned into logical blocks of exactly **4096 bytes**.

```text
+-------------------------------------------------------------------------------------+
| Block 0  | Block 1    | Block 2         | Block 3        | Blocks 4..35| Blocks 36+ |
| Boot     | Superblock | Inode Bitmap    | Block Bitmap   | Inode Table | Data Blocks|
| Block    | (FS Metadata) (Free/Used     | (Free/Used     | (Array of   | (Directory/|
| (Reserved)            |  Inodes)        |  Blocks)       |  Inodes)    | File Data) |
+-------------------------------------------------------------------------------------+
```

1. **Block 0 (Boot Block):** Reserved for bootloader bootstrap code (compatible with GRUB Multiboot).
2. **Block 1 (Superblock)**: Contains core metadata about disk geometry and starting blocks of all zones.
3. **Block 2 (Inode Bitmap)**: Tracks allocated and free inodes.
4. **Block 3 (Block Bitmap)**: Tracks allocated and free data blocks.
5. **Blocks 4..35 (Inode Table)**: Continuous array of fixed-size `inode` structures.
6. **Blocks 36+ (Data Blocks)**: The storage pool where file payloads and directory entry arrays reside.

---

## Architectural Core Features

* **Structure Alignment**: The size of `inode_t` is padded to exactly **128 bytes** (allowing exactly 32 inodes per 4KB block). The directory entry structure `dir_entry_t` occupies **64 bytes** (supporting up to 64 files/subfolders per directory data block (currently limmit is 64 files/subfolders in 1 folder)).
* **Extent-Based Addressing**: Instead of classic pointer chains or block lists, DFS relies on an array of extents `[Logical Block + Length + Physical Block]`. This approach allows large contiguous files (such as ELF binaries) to be described by a single short record, preventing fragmentation.

---

## Getting Started
```bash
# Clone the repository
git clone https://github.com/MrTop4ik/DFS
cd DFS

# Making PATH Dir
mkdir -p ~/.local/bin

# Adding Dir to PATH (if ur using zshrc just raplace .bashrc with .zshrc)
echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.bashrc
source ~/.bashrc

# Compiling Tools
make all
```

## Usage

### mkfs.dfs
```bash
mkfs.dfs <path_for_img> <size_in_mb>
```

### dfs-tools
```bash
dfs-tools <path_to_img> <command> <params>
```
| **Command** | **Params** | **Description** |
| :--- | :--- | :--- |
| `add` | **host_path** and **path** | Adding file by **host_path** to **path** in img |
| `mkdir` | **path** | Making dir by **path** |
| `ls` | **path**| Listing all dir entries by **path** |
| `rm` | **path** | Removing file or dir by **path** |
| `mv` | **path_from** and **path_to** | Moving file or dir by **path_from** to dir by **path** |

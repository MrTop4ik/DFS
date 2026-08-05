all:
	gcc src/mkfs.c -o mkfs.dfs
	gcc src/tools.c -o dfs-tools
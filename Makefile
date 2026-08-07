all:
	gcc src/mkfs.c -o ~/.local/bin/mkfs.dfs
	gcc src/tools.c -o ~/.local/bin/bindfs-tools

img:
	./mkfs.dfs disk.img 16
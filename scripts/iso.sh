#!/bin/sh
set -e

mkdir -p isodir
mkdir -p isodir/boot
mkdir -p isodir/boot/grub

cp kernel/los.kernel isodir/boot/los.kernel
cp root.romfs isodir/boot/root.romfs
cp root.ext2 isodir/boot/root.ext2
cat > isodir/boot/grub/grub.cfg << EOF
set timeout=1

menuentry "los" {
	multiboot /boot/los.kernel root.ext2 /bin/lsh
        module /boot/root.romfs root.romfs
        module /boot/root.ext2 root.ext2
}
EOF
grub-mkrescue -o los.iso isodir

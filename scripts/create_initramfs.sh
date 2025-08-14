#!/bin/bash
set -e

create_initramfs() {

    echo "Cleaning old initramfs..."
    rm -f busybox/_install/usr/bin/initramfs.cpio

    echo "Updating _install/src with target files..."
    mkdir -p busybox/_install/src
    rm -rf busybox/_install/src/*
    cp -r target/* busybox/_install/src/

    echo "Packaging everything into initramfs.cpio..."
    cd busybox/_install
    find . | cpio -o -H newc > ../../initramfs.cpio
    cd ../..

    echo "Initramfs created at initramfs.cpio"
}

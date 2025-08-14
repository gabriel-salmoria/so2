#!/bin/bash
set -e

boot_single_machine(){

    # actually run the qemu machine
    echo "Will start running one single qemu machine with the config provided"

    qemu-system-riscv64 \
        -machine virt \
        -nographic \
        -kernel Image \
        -initrd initramfs.cpio \
        -append "rdinit=/init"

}

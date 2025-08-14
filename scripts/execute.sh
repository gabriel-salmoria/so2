#!/bin/bash
set -e

source scripts/create_initramfs.sh
source scripts/boot_machine.sh

execute(){
    # make sure this is called from the root dir
    root_marker="scripts/"
    if [[ ! -d "$root_marker" ]]; then
        echo "Error: must run from project root"
        return 1
    fi

    echo "Creating initramfs.."
    sleep 1
    create_initramfs

    echo "Booting machine..."
    sleep 1
    boot_single_machine

}

execute

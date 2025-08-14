#!/bin/bash
set -e

source scripts/create_linux_image.sh
source scripts/create_busybox_config.sh

setup(){
    # make sure this is called from the root dir
    root_marker="scripts/"
    if [[ ! -d "$root_marker" ]]; then
        echo "Error: must run from project root"
        return 1
    fi

    echo "Creating linux config in 3 seconds..."
    sleep 3
    create_linux_image

    echo "Creating busybox config in 3 seconds..."
    sleep 3
    create_busybox_config
}

setup

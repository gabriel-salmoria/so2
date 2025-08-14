#!/bin/bash
set -e

create_linux_image(){

    # check required commands
    for cmd in riscv64-linux-gnu-gcc bc; do
        if ! command -v $cmd &> /dev/null; then
            echo "Error: $cmd is not installed or not in PATH."
            return 1
        fi
    done

    # get the image of linux (zipped)
    curl -LO https://cdn.kernel.org/pub/linux/kernel/v6.x/linux-6.15.5.tar.xz

    # unzip the mf
    tar -xvf linux-6.15.5.tar.xz

    rm -f linux-6.15.5.tar.xz

    # get inside
    mv linux-6.15.5 kernel

    cd kernel

    # reads and generates the configuration for riscv
    make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- defconfig

    # enable preemptive scheduler
    scripts/config --enable CONFIG_PREEMPT_RT_FULL

    # compiles the kernel with the amount of cpu cores that we have
    echo "Will take long and use all cpu cores! Compiling the linux kernel in 3 seconds..."
    sleep 3
    make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- -j$(nproc)

    # get back
    cd ..

    # copies the image that we just created to the root dir
    cp kernel/arch/riscv/boot/Image .
}

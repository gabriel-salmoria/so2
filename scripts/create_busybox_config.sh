#!/bin/bash
set -e

create_busybox_config(){

    # get busybox
    git clone https://github.com/mirror/busybox.git

    # lets get in this mf
    cd busybox

    # lets make the config file, also for riscv
    make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- defconfig

    # sed = stream editor, we just find the stuff and replace it.
    # Usage: sed -i 's/{find this thing in the file}/{replace it with this thing}' {file}


    # we need statically linked libraries. in our context, we don't have
    # access to /lib, which is where the shared objects for our normal C libs are.

    # add the static libraries stuff to the config
    sed -i 's/# CONFIG_STATIC is not set/CONFIG_STATIC=y/g' .config


    # disabled a lot of things that apparently don't work on riscv

    # Traffic Control (idk also)
    sed -i 's/CONFIG_TC=y/CONFIG_TC=n/g' .config

    # we won't have sha256 or md5
    sed -i 's/CONFIG_MD5SUM=y/CONFIG_MD5SUM=n/g' .config
    sed -i 's/CONFIG_FEATURE_MD5_SHA1_SUM_CHECK=y/CONFIG_FEATURE_MD5_SHA1_SUM_CHECK=n/g' .config

    # http stuff that uses md5
    sed -i 's/CONFIG_FEATURE_HTTPD_AUTH_MD5=y/CONFIG_FEATURE_HTTPD_AUTH_MD5=n/g' .config

    # disable sha1 also
    sed -i 's/CONFIG_SHA1SUM=y/CONFIG_SHA1SUM=n/g' .config
    sed -i 's/CONFIG_SHA1_HWACCEL=y/CONFIG_SHA1_HWACCEL=n/g' .config

    # ensure _install exists
    mkdir -p _install

    # NOW we compile this mutherfucker. we tell it to add our stuff that is on the (busybox/_install)
    make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- install CONFIG_PREFIX=$PWD/_install

    # remove the /linuxrc so that we don't have problems conflicting with the /init
    rm -f _install/linuxrc

    cd _install

    mkdir -p proc
    mkdir -p src

    # make the actual init file that will run the processes
    # (this is the thing that the kernel will execute after the boot is done)
    cat <<'EOF' > init
#!/bin/sh
mount -t proc proc /proc
echo "Booting minimal RT Linux..."

# Run main normally
/src/main

# If main exits, print message and start a shell
echo "Main terminated. Dropping to shell..."
exec /bin/sh
EOF


    # make it executable
    chmod +x init

    cd ..

}

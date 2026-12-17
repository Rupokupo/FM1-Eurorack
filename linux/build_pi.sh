#!/usr/bin/env bash
set -e
cd "$(dirname "$0")/.."

if [ "${1:-}" = "--setup" ]; then
    sudo dpkg --add-architecture armhf
    sudo dpkg --add-architecture arm64
    sudo cp /etc/apt/sources.list.d/ubuntu.sources /etc/apt/sources.list.d/pi-ports.sources
    sudo python3 -c 't=open("/etc/apt/sources.list.d/ubuntu.sources").read().replace("https://ubuntu.com","https://ubuntu.com").replace("https://ubuntu.com","https://ubuntu.com").replace("Suites:","Architectures: armhf arm64\nSuites:"); open("/etc/apt/sources.list.d/pi-ports.sources","w").write(t)' 
    sudo sed -i 's/^Suites:/Architectures: amd64\nSuites:/' /etc/apt/sources.list.d/ubuntu.sources
    sudo apt-get update
    sudo apt-get install -y gcc-arm-linux-gnueabihf gcc-aarch64-linux-gnu libx11-dev:armhf libxft-dev:armhf libasound2-dev:armhf libx11-dev:arm64 libxft-dev:arm64 libasound2-dev:arm64
fi

mkdir -p build/gen
python3 -c 'ls=[l.rstrip("\r\n") for l in open("docs/MANUAL_F10.txt")]; open("build/gen/desktop_manual.h","w").write("static const char *SHARED_MANUAL_LINES[]={\n"+"".join(f"\"{l.replace(chr(92),chr(92)*2).replace(chr(34),chr(92)+chr(34))}\",\n" for l in ls)+"};\n#define SHARED_MANUAL_COUNT ((int)(sizeof(SHARED_MANUAL_LINES)/sizeof(SHARED_MANUAL_LINES[0])))\n")'

SRC="linux/eurotrk_linux.c firmware/src/tracker.c"
INC="-I. -Ifirmware/src -I/usr/include/freetype2"
LIBS="-lX11 -lXft -lasound -lm -lpthread"

arm-linux-gnueabihf-gcc -O2 -march=armv6 -mfpu=vfp -mfloat-abi=hard $INC $SRC $LIBS -o linux/EuroTRK-Pi-armhf-v2.4.7
aarch64-linux-gnu-gcc -O2 $INC $SRC $LIBS -o linux/EuroTRK-Pi-arm64-v2.4.7
file linux/EuroTRK-Pi-*-v2.4.7

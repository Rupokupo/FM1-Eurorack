#!/usr/bin/env bash
set -e
cd "$(dirname "$0")/.."
mkdir -p build/gen build/pi-stubs

python3 -c 'ls=[l.rstrip("\r\n") for l in open("docs/MANUAL_F10.txt")]; open("build/gen/desktop_manual.h","w").write("static const char *SHARED_MANUAL_LINES[]={\n"+"".join(f"\"{l.replace(chr(92),chr(92)*2).replace(chr(34),chr(92)+chr(34))}\",\n" for l in ls)+"};\n#define SHARED_MANUAL_COUNT ((int)(sizeof(SHARED_MANUAL_LINES)/sizeof(SHARED_MANUAL_LINES[0])))\n")'

python3 - << 'PY'
import subprocess
for lib, path, soname in [
    ("X11", "/usr/lib/x86_64-linux-gnu/libX11.so.6", "libX11.so.6"),
    ("Xft", "/usr/lib/x86_64-linux-gnu/libXft.so.2", "libXft.so.2"),
    ("asound", "/usr/lib/x86_64-linux-gnu/libasound.so.2", "libasound.so.2"),
]:
    out = subprocess.check_output(["nm", "-D", "--defined-only", path]).decode()
    syms = sorted({l.split()[2].split("@")[0] for l in out.splitlines() if len(l.split()) >= 3 and l.split()[1] in ("T", "W", "D", "B") and not l.split()[2].startswith("_")})
    csrc = "".join(f"void {s}(void){{}}\n" for s in syms)
    open(f"build/pi-stubs/{lib}.c", "w").write(csrc)
    subprocess.check_call(["arm-linux-gnueabihf-gcc", "-marm", "-march=armv6", "-mfpu=vfp", "-mfloat-abi=hard", "-shared", "-fPIC", f"-Wl,-soname,{soname}", f"build/pi-stubs/{lib}.c", "-o", f"build/pi-stubs/lib{lib}_32.so"])
    subprocess.check_call(["aarch64-linux-gnu-gcc", "-shared", "-fPIC", f"-Wl,-soname,{soname}", f"build/pi-stubs/{lib}.c", "-o", f"build/pi-stubs/lib{lib}_64.so"])
PY

SRC="linux/eurotrk_linux.c firmware/src/tracker.c"
INC="-I. -Ifirmware/src -I/usr/include/freetype2"

arm-linux-gnueabihf-gcc -O2 -marm -march=armv6 -mfpu=vfp -mfloat-abi=hard $INC $SRC \
  build/pi-stubs/libX11_32.so build/pi-stubs/libXft_32.so build/pi-stubs/libasound_32.so -lm -lpthread \
  -o linux/EuroTRK-Pi-armhf-v2.4.7

aarch64-linux-gnu-gcc -O2 $INC $SRC \
  build/pi-stubs/libX11_64.so build/pi-stubs/libXft_64.so build/pi-stubs/libasound_64.so -lm -lpthread \
  -o linux/EuroTRK-Pi-arm64-v2.4.7

file linux/EuroTRK-Pi-*-v2.4.7

#!/bin/bash
# Usage: build.sh <path to acidanthera MacKernelSDK>. Builds SR9700Ethernet.kext next to this script.
set -euo pipefail
SDK=${1:?path to MacKernelSDK}; cd "$(dirname "$0")"
ID=$(plutil -extract CFBundleIdentifier raw Info.plist); VER=$(plutil -extract CFBundleVersion raw Info.plist)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F=(-arch x86_64 -mmacosx-version-min=10.15 -mkernel -nostdinc -isystem "$SDK/Headers" -DKERNEL -D__PRIVATE_SPI__ -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -O2 -Wall -Wextra -Wno-unused-parameter -Wno-deprecated-declarations)
clang++ -std=c++17 -fapple-kext -fno-rtti -fno-exceptions "${F[@]}" -c SR9700Ethernet.cpp -o "$T/driver.o"
cat > "$T/info.c" <<C
#include <mach/mach_types.h>
#include <mach/kmod.h>
extern kern_return_t _start(kmod_info_t *, void *);
extern kern_return_t _stop(kmod_info_t *, void *);
__attribute__((visibility("default"))) KMOD_EXPLICIT_DECL($ID, "$VER", _start, _stop)
__private_extern__ kmod_start_func_t *_realmain = 0;
__private_extern__ kmod_stop_func_t *_antimain = 0;
__private_extern__ int _kext_apple_cc = __APPLE_CC__;
C
clang "${F[@]}" -c "$T/info.c" -o "$T/info.o"
rm -rf SR9700Ethernet.kext; mkdir -p SR9700Ethernet.kext/Contents/MacOS
clang++ -arch x86_64 -mmacosx-version-min=10.15 -nostdlib -Xlinker -kext -Xlinker -export_dynamic "$T/driver.o" "$T/info.o" -L"$SDK/Library/x86_64" -lkmod -o SR9700Ethernet.kext/Contents/MacOS/SR9700Ethernet
cp Info.plist SR9700Ethernet.kext/Contents/Info.plist; plutil -lint SR9700Ethernet.kext/Contents/Info.plist
file SR9700Ethernet.kext/Contents/MacOS/SR9700Ethernet

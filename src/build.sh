#!/bin/sh
# Only needed if you change the source. Needs pspdev (https://pspdev.github.io) in PATH. Makes ../data/hook.bin and ../data/hook.json
set -e
cd "$(dirname "$0")"
python3 mesh.py
psp-gcc -Os -fno-math-errno -fno-tree-loop-distribute-patterns -G0 -Wall -ffreestanding -fno-builtin -fno-strict-aliasing -fno-toplevel-reorder -c hook.c -o hook.o
psp-gcc -G0 -c tramp.S -o tramp.o
psp-ld -T hook.ld -o hook.elf hook.o tramp.o
psp-objcopy -O binary hook.elf ../data/hook.bin
psp-nm hook.elf | awk 'BEGIN{printf "{"} $3 ~ /^(process|pads|tilt_site|finish|visible|cuts|cutter|haze|skin|pose_index|pose_data)$/ {printf "%s\"%s\": \"0x%s\"", s, $3, $1; s=", "} END{print "}"}' > ../data/hook.json
rm -f hook.o tramp.o hook.elf person.h poses.h face.h
cat ../data/hook.json

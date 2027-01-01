# Compiles the PSP code: needs pspdev (https://pspdev.github.io). usage: bash build.sh 1000|2000
cd "$(dirname "$0")" || exit 1; W="-Os -fno-math-errno -fno-tree-loop-distribute-patterns -G0 -Wall -ffreestanding -fno-builtin -fno-strict-aliasing -fno-toplevel-reorder"
N=0x0; [ "$1" = 2000 ] && N=0x10800000                    # the sharper city, right behind the original game on the disc
printf '#define PAK2_SIZE %s\n#define PAK2_PATH "disc0:/sce_lbn0x6bcd0_size%s"\n' $N $N > pak2.h
psp-gcc $W -c big.c -o big.o && psp-gcc -G0 -c big.S -o bigS.o && psp-ld -T big.ld -o big.elf big.o bigS.o && psp-objcopy -O binary big.elf big.bin && echo "#define BIG_INFO 0x$(psp-nm big.elf | awk '$3=="far_"{print $1}')" > big_info.h || exit 1
psp-gcc $W -c hook.c -o hook.o && psp-gcc -G0 -c tramp.S -o tramp.o && psp-ld -T hook.ld -o hook.elf hook.o tramp.o && psp-objcopy -O binary hook.elf hook.bin && ls -l hook.bin big.bin
# patch.py then puts them into your own unlocked program, and app/parts/recipe-*.txt is the list of those changes.

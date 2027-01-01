TARGET = ctw3d_installer
OBJS = main.o face.o
CFLAGS = -O2 -G0 -Wall -Wno-misleading-indentation -Wno-parentheses -fno-strict-aliasing
LIBS = -lpng -lz -lm -lpsppower
BUILD_PRX = 1
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = CTW 3D installer
PSP_EBOOT_ICON = ICON0.PNG
PSP_EBOOT_PIC1 = PIC1.PNG
PSP_EBOOT_PSAR = data.bin
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

ifeq ($(strip $(DEVKITXENON)),)
$(error DEVKITXENON nao definido)
endif
include $(DEVKITXENON)/rules

CFLAGS = -O2 -Wall $(MACHDEP) -I$(LIBXENON_INC)
LDFLAGS = $(MACHDEP) -T $(LDSCRIPT) -L$(LIBXENON_LIB)

all: bichinho.elf32

main.o: main.c
	$(CC) $(CFLAGS) -c main.c -o main.o

bichinho.elf: main.o
	$(CC) main.o $(LDFLAGS) -lxenon -lm -lc -o bichinho.elf

bichinho.elf32: bichinho.elf
	$(OBJCOPY) -O elf32-powerpc --adjust-vma 0x80000000 bichinho.elf bichinho.elf32

CC = gcc
CFLAGS = -Wall -Wextra -O2 -ffreestanding -fno-stack-protector -fno-stack-check -fno-lto -fno-pie -fno-pic -m64 -march=x86-64 -mno-80387 -mno-mmx -mno-sse -mno-sse2 -mno-red-zone -mcmodel=large
LDFLAGS = -nostdlib -static -T linker.ld

all: test_app.elf

test_app.elf: test_app.c
	$(CC) $(CFLAGS) $(LDFLAGS) test_app.c -o test_app.elf

clean:
	rm -f test_app.elf

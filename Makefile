BIN=packer
CC=gcc
FLAGS=-Wall -Wextra -Werror -Wno-override-init -I./toolchain -I./src
SRCS=$(addprefix src/, packer.c) $(addprefix toolchain/, *.c)

all: $(BIN)

$(BIN): $(SRCS)
	$(CC) $(FLAGS) $^ -o $@

stub:
	cpp -P src/packer_asm_stub.s > temp_stub.s && nasm -f bin -o src/stub.bin temp_stub.s && rm temp_stub.s

clean:
	rm -rf $(BIN) packed

.PHONY: all clean stub

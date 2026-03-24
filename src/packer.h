#ifndef PACKER_H
#define PACKER_H

#ifndef PACKER_ASMSTUB

 #include <sys/stat.h>
 #include <stdio.h>
 #include <elf.h>
 #include <stdlib.h>
 #include <stdarg.h>
 #include <fcntl.h>
 #include <unistd.h>
 #include <macros.h>
 #include <errno.h>
 #include <string.h>
 #include <arena.h>

 #ifdef EVAL_42
 #define BIN_NAME	"woody"
 #else
 #define BIN_NAME	"packed"
 #endif

 #define STUB_NAME	"src/stub.bin"

#endif

#define KEY		"69BIGASSKEY69"
#define KEY_SIZE	13

#endif

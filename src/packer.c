#include <packer.h>

static void
error_throw(char* msg, int has_errno, ...)
{
	va_list	args;

	va_start(args, has_errno);
	vfprintf(stderr, msg, args);
	va_end(args);

	if (has_errno)
		fprintf(stderr, ": %s\n", strerror(errno));
	else
		fprintf(stderr, "\n");

	exit(1);
}

static inline int
get_file(char* filename)
{
	int	file = open(filename, O_RDWR);

	if (file == -1)
		error_throw("Error: could not open file %s.", 1, filename);

	return file;
}

static inline void
obfuscate(unsigned char* data, unsigned int size)
{
	const char	key[] = KEY;
	
	for (unsigned int i = 0; i < size; i++)
		data[i] ^= key[i % KEY_SIZE];
}

static inline void
patch_stub(
	unsigned char* stub,
	unsigned int stub_size,
	unsigned long target_vma,
	unsigned long target_len,
	unsigned long original_e_entry,
	unsigned long stub_self_vaddr)
{
	for (unsigned int i = 0; i < stub_size - 8; i++)
	{
		unsigned long	*val = (unsigned long*)&stub[i];

		if (*val == 0xAAAAAAAAAAAAAAAA) *val = target_vma;
		if (*val == 0xBBBBBBBBBBBBBBBB) *val = target_len;
		if (*val == 0xCCCCCCCCCCCCCCCC) *val = original_e_entry;
		if (*val == 0xDDDDDDDDDDDDDDDD) *val = stub_self_vaddr;
	}
}

int
main(int argc, char** argv)
{
	if (argc != 2)
		error_throw("Usage: %s <elf_file>", 0, argv[0]);

	char*		filename	= argv[1];
	int		file		= get_file(filename);
	int		fstub		= get_file(STUB_NAME);
	arena_t*	arena		= ARENA_ALLOC();
	struct stat	st;

	// --- read target binary ---
	if (fstat(file, &st) == -1)
		error_throw("Error: could not get %s size.", 1, filename);
	unsigned int	file_size	= st.st_size;
	unsigned char*	file_as_bytes	= ARENA_PUSH_ARRAY(arena, unsigned char, file_size);
	if (read(file, file_as_bytes, file_size) == -1)
		error_throw("Error: could not read %s.", 1, filename);

	// --- read stub ---
	if (fstat(fstub, &st) == -1)
		error_throw("Error: could not get stub size.", 1, STUB_NAME);
	unsigned int	stub_size	= st.st_size;
	unsigned char*	stub_as_bytes	= ARENA_PUSH_ARRAY(arena, unsigned char, stub_size);
	if (read(fstub, stub_as_bytes, stub_size) == -1)
		error_throw("Error: could not read stub.", 1, STUB_NAME);

	// --- validate ELF ---
	Elf64_Ehdr*	ehdr = (Elf64_Ehdr*)file_as_bytes;
	if (ehdr->e_ident[EI_MAG0] != ELFMAG0
		|| ehdr->e_ident[EI_MAG1] != ELFMAG1
		|| ehdr->e_ident[EI_MAG2] != ELFMAG2
		|| ehdr->e_ident[EI_MAG3] != ELFMAG3)
		error_throw("Error: not an ELF file.", 0);
	if (ehdr->e_ident[EI_CLASS] != ELFCLASS64)
		error_throw("Error: only ELF64 is supported.", 0);

	Elf64_Addr	last_entry	= ehdr->e_entry;

	// --- find R-X PT_LOAD (skip vaddr==0 metadata segment) ---
	Elf64_Phdr*	phdrs		= (Elf64_Phdr*)(file_as_bytes + ehdr->e_phoff);
	Elf64_Phdr*	phdr_rx		= NULL;
	Elf64_Phdr*	phdr_next	= NULL;

	for (int i = 0; i < ehdr->e_phnum; i++)
	{
		Elf64_Phdr*	p = &phdrs[i];
		if (p->p_type != PT_LOAD)		continue;
		if (!(p->p_flags & PF_X))		continue;
		if (p->p_offset == 0)			continue;

		phdr_rx = p;
		for (int j = i + 1; j < ehdr->e_phnum; j++)
		{
			if (phdrs[j].p_type == PT_LOAD)
			{
				phdr_next = &phdrs[j];
				break;
			}
		}
		break;
	}

	if (!phdr_rx || !phdr_next)
		error_throw("Error: could not find PT_LOAD segments.", 0);

	Elf64_Off	seg_end		= phdr_rx->p_offset + phdr_rx->p_filesz;
	Elf64_Off	gap		= phdr_next->p_offset - seg_end;
	Elf64_Addr	stub_vaddr	= phdr_rx->p_vaddr + phdr_rx->p_filesz;

	if (gap < stub_size)
		error_throw("Error: not enough space in gap (%u < %u).", 0, (unsigned)gap, stub_size);

	// --- find .text section ---
	Elf64_Shdr*	shdrs		= (Elf64_Shdr*)(file_as_bytes + ehdr->e_shoff);
	Elf64_Shdr*	shstrtab_hdr	= &shdrs[ehdr->e_shstrndx];
	char*		shstrtab	= (char*)(file_as_bytes + shstrtab_hdr->sh_offset);
	Elf64_Shdr*	shtext		= NULL;

	for (int i = 0; i < ehdr->e_shnum; i++)
	{
		if (strcmp(shstrtab + shdrs[i].sh_name, ".text") == 0)
		{
			shtext = &shdrs[i];
			break;
		}
	}
	if (!shtext)
		error_throw("Error: could not find .text section.", 0);

	// --- obfuscate .text in the buffer ---
	obfuscate(file_as_bytes + shtext->sh_offset, shtext->sh_size);

	// --- patch stub placeholders ---
	patch_stub(stub_as_bytes, stub_size,
		shtext->sh_addr,
		shtext->sh_size,
		last_entry,
		stub_vaddr);

	printf("seg_end:    0x%lx\n", seg_end);
	printf("stub_vaddr: 0x%lx\n", stub_vaddr);
	printf("gap:        0x%lx\n", gap);
	printf("phdr_rx->p_offset: 0x%lx\n", phdr_rx->p_offset);
	printf("phdr_rx->p_filesz: 0x%lx\n", phdr_rx->p_filesz);
	printf("phdr_rx->p_vaddr:  0x%lx\n", phdr_rx->p_vaddr);

	// --- copy stub into the gap ---
	memcpy(file_as_bytes + seg_end, stub_as_bytes, stub_size);

	// --- patch ELF headers ---
	ehdr->e_entry		= stub_vaddr;
	phdr_rx->p_filesz	+= stub_size;
	phdr_rx->p_memsz	+= stub_size;

	// --- write output ---
	int	out = open(BIN_NAME, O_CREAT | O_WRONLY | O_TRUNC, 0755);
	if (out == -1)
		error_throw("Error: could not open output file.", 1);
	if (write(out, file_as_bytes, file_size) != (ssize_t)file_size)
		error_throw("Error: write failed.", 1);
	close(out);
	close(file);
	close(fstub);

	return 0;
}

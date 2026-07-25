#ifndef ELF_PARSER_H
#define ELF_PARSER_H

#include <synlibc.h>

#define EI_NIDENT   16
#define ELFMAG      "\177ELF"
#define ELFCLASS64  2
#define SHT_NULL    0
#define SHT_PROGBITS 1
#define SHT_SYMTAB  2
#define SHT_STRTAB  3

#define STT_FUNC    2

typedef struct {
    unsigned char e_ident[EI_NIDENT];
    uint16_t e_type, e_machine;
    uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum;
    uint16_t e_shentsize, e_shnum, e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t sh_name, sh_type;
    uint64_t sh_flags, sh_addr, sh_offset, sh_size;
    uint32_t sh_link, sh_info;
    uint64_t sh_addralign, sh_entsize;
} Elf64_Shdr;

typedef struct {
    uint32_t st_name;
    unsigned char st_info, st_other;
    uint16_t st_shndx;
    uint64_t st_value, st_size;
} Elf64_Sym;

typedef struct {
    uint8_t *data;
    size_t size;
    Elf64_Ehdr *ehdr;
    Elf64_Shdr *shdrs;
    const char *shstrtab;
    
    Elf64_Shdr *symtab_sh;
    Elf64_Shdr *strtab_sh;
    Elf64_Shdr *debug_line_sh;
} elf_ctx_t;

int elf_open(const char *path, elf_ctx_t *ctx);
void elf_close(elf_ctx_t *ctx);
Elf64_Shdr *elf_find_section(elf_ctx_t *ctx, const char *name);
const char *elf_find_function(elf_ctx_t *ctx, uint64_t addr,
                              uint64_t *out_func_start, uint64_t *out_func_size);

#endif /* ELF_PARSER_H */
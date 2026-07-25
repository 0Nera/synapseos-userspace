// apps/addr2line/elf_parser.c
// elf parser for addr2line

#include "elf_parser.h"

int elf_open(const char *path, elf_ctx_t *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    
    int fd = syn_vfs_open(path, O_RDONLY, 0);
    if (fd < 0) {
        syn_printf("[addr2line] Cannot open '%s'\n", path);
        return -1;
    }
    
    off_t end = syn_vfs_seek(fd, 0, SEEK_END);
    if (end <= 0) {
        syn_vfs_close(fd);
        return -1;
    }
    syn_vfs_seek(fd, 0, SEEK_SET);
    
    ctx->size = (size_t)end;
    ctx->data = (uint8_t *)malloc(ctx->size);
    if (!ctx->data) {
        syn_printf("[addr2line] Out of memory (%u bytes)\n", ctx->size);
        syn_vfs_close(fd);
        return -1;
    }
    
    size_t off = 0;
    while (off < ctx->size) {
        ssize_t r = syn_vfs_read(fd, ctx->data + off, ctx->size - off);
        if (r <= 0) {
            syn_printf("[addr2line] Read error\n");
            free(ctx->data);
            ctx->data = NULL;
            syn_vfs_close(fd);
            return -1;
        }
        off += (size_t)r;
    }
    syn_vfs_close(fd);
    
    if (ctx->size < sizeof(Elf64_Ehdr)) {
        syn_printf("[addr2line] File too small for ELF\n");
        free(ctx->data); ctx->data = NULL;
        return -1;
    }
    ctx->ehdr = (Elf64_Ehdr *)ctx->data;
    if (memcmp(ctx->ehdr->e_ident, ELFMAG, 4) != 0 ||
        ctx->ehdr->e_ident[4] != ELFCLASS64) {
        syn_printf("[addr2line] Not a 64-bit ELF\n");
        free(ctx->data); ctx->data = NULL;
        return -1;
    }
    
    if (ctx->ehdr->e_shoff + ctx->ehdr->e_shnum * ctx->ehdr->e_shentsize > ctx->size) {
        syn_printf("[addr2line] Corrupted section table\n");
        free(ctx->data); ctx->data = NULL;
        return -1;
    }
    ctx->shdrs = (Elf64_Shdr *)(ctx->data + ctx->ehdr->e_shoff);
    
    if (ctx->ehdr->e_shstrndx < ctx->ehdr->e_shnum) {
        Elf64_Shdr *shstr = &ctx->shdrs[ctx->ehdr->e_shstrndx];
        ctx->shstrtab = (const char *)(ctx->data + shstr->sh_offset);
    }
    
    for (uint16_t i = 0; i < ctx->ehdr->e_shnum; i++) {
        Elf64_Shdr *sh = &ctx->shdrs[i];
        const char *name = ctx->shstrtab ? (ctx->shstrtab + sh->sh_name) : "";
        
        if (sh->sh_type == SHT_SYMTAB) {
            ctx->symtab_sh = sh;
            if (sh->sh_link < ctx->ehdr->e_shnum) {
                ctx->strtab_sh = &ctx->shdrs[sh->sh_link];
            }
        }
        if (strcmp(name, ".debug_line") == 0 && sh->sh_type == SHT_PROGBITS) {
            ctx->debug_line_sh = sh;
        }
    }
    
    if (!ctx->symtab_sh) {
        syn_printf("[addr2line] Warning: no .symtab found (compile with -g)\n");
    }
    
    return 0;
}

void elf_close(elf_ctx_t *ctx) {
    if (ctx->data) {
        free(ctx->data);
        ctx->data = NULL;
    }
}

Elf64_Shdr *elf_find_section(elf_ctx_t *ctx, const char *name) {
    if (!ctx->shstrtab) return NULL;
    for (uint16_t i = 0; i < ctx->ehdr->e_shnum; i++) {
        Elf64_Shdr *sh = &ctx->shdrs[i];
        if (strcmp(ctx->shstrtab + sh->sh_name, name) == 0) {
            return sh;
        }
    }
    return NULL;
}

const char *elf_find_function(elf_ctx_t *ctx, uint64_t addr,
                              uint64_t *out_func_start, uint64_t *out_func_size) {
    if (!ctx->symtab_sh || !ctx->strtab_sh) return NULL;
    
    Elf64_Sym *syms = (Elf64_Sym *)(ctx->data + ctx->symtab_sh->sh_offset);
    size_t count = ctx->symtab_sh->sh_size / sizeof(Elf64_Sym);
    const char *strtab = (const char *)(ctx->data + ctx->strtab_sh->sh_offset);
    
    const char *best_name = NULL;
    uint64_t best_start = 0;
    uint64_t best_size = 0;
    
    for (size_t i = 0; i < count; i++) {
        Elf64_Sym *s = &syms[i];
        /* STT_FUNC = функция, значение > 0, попадает в диапазон */
        if ((s->st_info & 0x0F) != STT_FUNC) continue;
        if (s->st_value == 0) continue;
        if (addr < s->st_value) continue;
        
        uint64_t end = s->st_value + (s->st_size ? s->st_size : 1);
        if (addr < end) {
            /* Точное попадание — берём самое узкое совпадение */
            if (!best_name || s->st_size < best_size) {
                best_name = strtab + s->st_name;
                best_start = s->st_value;
                best_size = s->st_size;
            }
        }
    }
    
    if (out_func_start) *out_func_start = best_start;
    if (out_func_size)  *out_func_size  = best_size;
    return best_name;
}
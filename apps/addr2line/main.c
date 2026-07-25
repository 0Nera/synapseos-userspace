// apps/addr2line/main.c
// addr2line - addr2line clone for SynapseOS
// Usage: addr2line <elf-file> <addr> [addr...]
/*
    int main(int argc, char **argv) - entry point of the program
*/
#include <synlibc.h>
#include "elf_parser.h"
#include "dwarf_line.h"

static void print_help(void) {
    syn_printf("Usage: addr2line <elf-file> <addr> [addr...]\n");
    syn_printf("       addr2line -f <elf-file> <addr> [addr...]\n");
    syn_printf("\n");
    syn_printf("Options:\n");
    syn_printf("  -f         Also print function name\n");
    syn_printf("  -e <file>  ELF file\n");
    syn_printf("  -h         Show this help\n");
    syn_printf("\n");
    syn_printf("Compile target with -g to get file:line info.\n");
}

static uint64_t parse_address(const char *s) {
    uint64_t v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        while (*s) {
            v <<= 4;
            if (*s >= '0' && *s <= '9') v |= (*s - '0');
            else if (*s >= 'a' && *s <= 'f') v |= (*s - 'a' + 10);
            else if (*s >= 'A' && *s <= 'F') v |= (*s - 'A' + 10);
            else break;
            s++;
        }
    } else {
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + (*s - '0');
            s++;
        }
    }
    return v;
}

static void resolve_path(const char *input, char *out, size_t out_size) {
    if (!input || *input == '\0') { out[0] = '\0'; return; }
    if (input[0] == '/') {
        size_t i = 0;
        while (input[i] && i < out_size - 1) { out[i] = input[i]; i++; }
        out[i] = '\0';
        return;
    }
    char cwd[256];
    if (syn_vfs_getcwd(cwd, sizeof(cwd)) != 0) {
        cwd[0] = '/'; cwd[1] = '\0';
    }
    size_t i = 0;
    while (cwd[i] && i < out_size - 1) { out[i] = cwd[i]; i++; }
    if (i > 0 && out[i-1] != '/' && i < out_size - 1) out[i++] = '/';
    size_t j = 0;
    while (input[j] && i < out_size - 1) out[i++] = input[j++];
    out[i] = '\0';
}

int main(int argc, char **argv) {
    int print_func = 0;
    const char *elf_path = NULL;
    
    int i = 1;
    while (i < argc) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_help();
            return 0;
        } else if (strcmp(argv[i], "-f") == 0) {
            print_func = 1;
            i++;
        } else if (strcmp(argv[i], "-e") == 0) {
            if (i + 1 >= argc) {
                syn_printf("addr2line: -e requires an argument\n");
                return 1;
            }
            elf_path = argv[i + 1];
            i += 2;
        } else if (argv[i][0] == '-') {
            i++;
        } else {
            if (!elf_path) {
                elf_path = argv[i++];
            } else {
                break;
            }
        }
    }
    
    if (!elf_path || i >= argc) {
        print_help();
        return 1;
    }
    
    char resolved[256];
    resolve_path(elf_path, resolved, sizeof(resolved));
    
    elf_ctx_t ctx;
    if (elf_open(resolved, &ctx) != 0) {
        char alt[256];
        const char *prefix = "/root/apps/";
        size_t k = 0;
        while (prefix[k]) { alt[k] = prefix[k]; k++; }
        size_t j = 0;
        while (elf_path[j] && k < sizeof(alt) - 1) alt[k++] = elf_path[j++];
        alt[k] = '\0';
        if (elf_open(alt, &ctx) != 0) return 1;
    }
    
    syn_printf("[addr2line] Loaded ELF (%u bytes), ", ctx.size);
    syn_printf("symtab=%s, debug_line=%s\n",
               ctx.symtab_sh ? "yes" : "no",
               ctx.debug_line_sh ? "yes" : "no");
    
    while (i < argc) {
        uint64_t addr = parse_address(argv[i]);
        
        uint64_t func_start = 0, func_size = 0;
        const char *func_name = elf_find_function(&ctx, addr, &func_start, &func_size);
        
        dwarf_line_result_t lr;
        dwarf_find_line(&ctx, addr, &lr);
        
        if (print_func) {
            syn_printf("%s\n", func_name ? func_name : "??");
        }
        if (lr.found) {
            syn_printf("%s:%u\n", lr.filename, lr.line);
        } else {
            syn_printf("??:0\n");
        }
        
        i++;
    }
    
    elf_close(&ctx);
    return 0;
}
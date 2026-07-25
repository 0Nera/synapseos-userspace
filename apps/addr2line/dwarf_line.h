#ifndef DWARF_LINE_H
#define DWARF_LINE_H

#include "elf_parser.h"

typedef struct {
    const char *filename;
    uint32_t line;
    uint32_t column;
    int found;
} dwarf_line_result_t;

/*
 * Ищет информацию о файле и строке для заданного адреса
 * в секции .debug_line. Возвращает 0 при успехе.
 */
int dwarf_find_line(elf_ctx_t *ctx, uint64_t addr, dwarf_line_result_t *out);

#endif /* DWARF_LINE_H */
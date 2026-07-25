// apps/addr2line/dwarf_line.c
// LEB128 decoder for addr2line

#include "dwarf_line.h"

static uint64_t read_uleb128(const uint8_t **p, const uint8_t *end) {
    uint64_t result = 0;
    unsigned shift = 0;
    while (*p < end) {
        uint8_t byte = *(*p)++;
        result |= (uint64_t)(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) break;
        shift += 7;
    }
    return result;
}

static int64_t read_sleb128(const uint8_t **p, const uint8_t *end) {
    int64_t result = 0;
    unsigned shift = 0;
    uint8_t byte = 0;
    while (*p < end) {
        byte = *(*p)++;
        result |= (int64_t)(byte & 0x7F) << shift;
        shift += 7;
        if ((byte & 0x80) == 0) break;
    }
    if (shift < 64 && (byte & 0x40)) {
        result |= -((int64_t)1 << shift);
    }
    return result;
}

static uint16_t read_u16(const uint8_t **p) {
    uint16_t v = (*p)[0] | ((uint16_t)(*p)[1] << 8);
    *p += 2;
    return v;
}

static uint32_t read_u32(const uint8_t **p) {
    uint32_t v = (*p)[0] | ((uint32_t)(*p)[1] << 8) |
                 ((uint32_t)(*p)[2] << 16) | ((uint32_t)(*p)[3] << 24);
    *p += 4;
    return v;
}

static uint64_t read_u64(const uint8_t **p) {
    uint64_t lo = read_u32(p);
    uint64_t hi = read_u32(p);
    return lo | (hi << 32);
}

#define DW_LNS_copy             1
#define DW_LNS_advance_pc       2
#define DW_LNS_advance_line     3
#define DW_LNS_set_file         4
#define DW_LNS_set_column       5
#define DW_LNS_negate_stmt      6
#define DW_LNS_set_basic_block  7
#define DW_LNS_const_add_pc     8
#define DW_LNS_fixed_advance_pc 9

#define DW_LNE_end_sequence     1
#define DW_LNE_set_address      2
#define DW_LNE_define_file      3

typedef struct {
    uint64_t address;
    uint32_t file;
    uint32_t line;
    uint32_t column;
    uint8_t  is_stmt;
    uint8_t  basic_block;
    uint8_t  end_sequence;
} LineState;

static void reset_state(LineState *s, int default_is_stmt) {
    s->address = 0;
    s->file = 1;
    s->line = 1;
    s->column = 0;
    s->is_stmt = default_is_stmt;
    s->basic_block = 0;
    s->end_sequence = 0;
}

int dwarf_find_line(elf_ctx_t *ctx, uint64_t target_addr, dwarf_line_result_t *out) {
    out->filename = NULL;
    out->line = 0;
    out->column = 0;
    out->found = 0;
    
    if (!ctx->debug_line_sh) return -1;
    
    const uint8_t *sec = ctx->data + ctx->debug_line_sh->sh_offset;
    const uint8_t *sec_end = sec + ctx->debug_line_sh->sh_size;
    const uint8_t *p = sec;
    
    #define MAX_FILES 256
    const char *filenames[MAX_FILES];
    int file_count = 0;
    filenames[0] = "<unknown>";
    
    while (p < sec_end) {
        const uint8_t *unit_start = p;
        uint64_t unit_length = read_u32(&p);
        if (unit_length == 0xFFFFFFFF) {
            unit_length = read_u64(&p);
        }
        const uint8_t *unit_end = p + unit_length;
        if (unit_end > sec_end) break;
        
        uint16_t version = read_u16(&p);
        (void)version;
        uint32_t header_length = read_u32(&p);
        const uint8_t *program_start = p + header_length;
        
        uint8_t minimum_instruction_length = *p++;
        uint8_t maximum_operations_per_instruction = *p++;
        if (version < 4) {
            p--;
        }
        p = unit_start + 4 + 2 + 4;
        
        p = unit_start + 4;
        version = read_u16(&p);
        header_length = read_u32(&p);
        program_start = p + header_length;
        
        uint8_t min_insn_len = *p++;
        uint8_t max_ops_per_insn = (version >= 4) ? *p++ : 1;
        uint8_t line_base = (uint8_t)*p++;
        uint8_t line_range = *p++;
        uint8_t opcode_base = *p++;
        
        uint8_t std_opcode_lengths[32] = {0};
        for (uint8_t i = 1; i < opcode_base && i < 32; i++) {
            std_opcode_lengths[i] = (uint8_t)read_uleb128(&p, unit_end);
        }
        
        const char *directories[256];
        int dir_count = 0;
        directories[0] = "";
        dir_count = 1;
        while (p < unit_end && *p != 0) {
            directories[dir_count++] = (const char *)p;
            while (p < unit_end && *p) p++;
            p++;
        }
        p++;
        
        file_count = 1;
        filenames[0] = "<unknown>";
        while (p < unit_end && *p != 0) {
            const char *fname = (const char *)p;
            while (p < unit_end && *p) p++; p++;
            uint64_t dir_idx = read_uleb128(&p, unit_end);
            read_uleb128(&p, unit_end);
            read_uleb128(&p, unit_end);
            
            if (file_count < MAX_FILES) {
                static char pathbuf[MAX_FILES][512];
                char *dst = pathbuf[file_count];
                size_t di = 0;
                if (dir_idx > 0 && dir_idx < (uint64_t)dir_count) {
                    const char *d = directories[dir_idx];
                    while (*d && di < 500) dst[di++] = *d++;
                    if (di > 0 && dst[di-1] != '/' && di < 500) dst[di++] = '/';
                }
                while (*fname && di < 510) dst[di++] = *fname++;
                dst[di] = '\0';
                filenames[file_count] = pathbuf[file_count];
                file_count++;
            }
        }
        p++;
        
        LineState state;
        reset_state(&state, 1);
        p = program_start;
        
        uint64_t best_addr = 0;
        const char *best_file = NULL;
        uint32_t best_line = 0;
        
        while (p < unit_end) {
            uint8_t opcode = *p++;
            
            if (opcode == 0) {
                uint64_t ext_len = read_uleb128(&p, unit_end);
                const uint8_t *ext_end = p + ext_len;
                uint8_t ext_op = *p++;
                
                switch (ext_op) {
                    case DW_LNE_end_sequence:
                        state.end_sequence = 1;
                        if (target_addr >= best_addr && target_addr < state.address && best_file) {
                            out->filename = best_file;
                            out->line = best_line;
                            out->found = 1;
                            return 0;
                        }
                        reset_state(&state, 1);
                        best_addr = 0; best_file = NULL; best_line = 0;
                        break;
                    case DW_LNE_set_address:
                        state.address = read_u64(&p);
                        break;
                    case DW_LNE_define_file:
                        while (*p) p++; p++;
                        read_uleb128(&p, ext_end);
                        read_uleb128(&p, ext_end);
                        read_uleb128(&p, ext_end);
                        break;
                    default:
                        p = ext_end;
                        break;
                }
                p = ext_end;
            }
            else if (opcode < opcode_base) {
                switch (opcode) {
                    case DW_LNS_copy:
                        if (target_addr == state.address) {
                            out->filename = (state.file < (uint32_t)file_count)
                                            ? filenames[state.file] : "?";
                            out->line = state.line;
                            out->found = 1;
                            return 0;
                        }
                        if (state.address <= target_addr && state.address > best_addr) {
                            best_addr = state.address;
                            best_file = (state.file < (uint32_t)file_count)
                                        ? filenames[state.file] : "?";
                            best_line = state.line;
                        }
                        state.basic_block = 0;
                        break;
                    case DW_LNS_advance_pc: {
                        uint64_t adv = read_uleb128(&p, unit_end);
                        if (max_ops_per_insn == 1) {
                            state.address += adv * min_insn_len;
                        } else {
                            uint64_t op_index = (state.address % (uint64_t)max_ops_per_insn) + adv;
                            state.address += (op_index / max_ops_per_insn) * min_insn_len;
                        }
                        break;
                    }
                    case DW_LNS_advance_line:
                        state.line += (int32_t)read_sleb128(&p, unit_end);
                        break;
                    case DW_LNS_set_file:
                        state.file = (uint32_t)read_uleb128(&p, unit_end);
                        break;
                    case DW_LNS_set_column:
                        state.column = (uint32_t)read_uleb128(&p, unit_end);
                        break;
                    case DW_LNS_negate_stmt:
                        state.is_stmt = !state.is_stmt;
                        break;
                    case DW_LNS_set_basic_block:
                        state.basic_block = 1;
                        break;
                    case DW_LNS_const_add_pc: {
                        uint8_t adjusted = 255 - opcode_base;
                        uint64_t adv = adjusted / line_range;
                        state.address += adv * min_insn_len;
                        break;
                    }
                    case DW_LNS_fixed_advance_pc:
                        state.address += read_u16(&p);
                        break;
                    default:
                        for (uint8_t i = 0; i < std_opcode_lengths[opcode]; i++) {
                            read_uleb128(&p, unit_end);
                        }
                        break;
                }
            }
            else {
                uint8_t adjusted = opcode - opcode_base;
                uint64_t addr_adv = (adjusted / line_range) * min_insn_len;
                int32_t line_inc = line_base + (adjusted % line_range);
                
                state.address += addr_adv;
                state.line += line_inc;
                
                if (target_addr == state.address) {
                    out->filename = (state.file < (uint32_t)file_count)
                                    ? filenames[state.file] : "?";
                    out->line = state.line;
                    out->found = 1;
                    return 0;
                }
                if (state.address <= target_addr && state.address > best_addr) {
                    best_addr = state.address;
                    best_file = (state.file < (uint32_t)file_count)
                                ? filenames[state.file] : "?";
                    best_line = state.line;
                }
                state.basic_block = 0;
            }
        }
        
        if (best_file && best_addr > 0) {
            out->filename = best_file;
            out->line = best_line;
            out->found = 1;
            return 0;
        }
        
        p = unit_end;
    }
    
    return -1;
}
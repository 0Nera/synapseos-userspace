#include <synlibc.h>

size_t strlen(const char *str) {
    size_t len = 0;
    while (str[len] != '\0') len++;
    return len;
}

char *strcpy(char *dest, const char *src) {
    char *d = dest;
    while ((*d++ = *src++));
    return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) dest[i] = src[i];
    for (; i < n; i++) dest[i] = '\0';
    return dest;
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) { s1++; s2++; }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

int strncmp(const char *s1, const char *s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i]) return (unsigned char)s1[i] - (unsigned char)s2[i];
        else if (s1[i] == '\0') return 0;
    }
    return 0;
}

char *strcat(char *dest, const char *src) {
    char *d = dest;
    while (*d) d++;
    while ((*d++ = *src++));
    return dest;
}

char *strncat(char *dest, const char *src, size_t n) {
    char *d = dest;
    while (*d) d++;
    size_t i = 0;
    while (i < n && src[i] != '\0') { d[i] = src[i]; i++; }
    d[i] = '\0';
    return dest;
}

char *strchr(const char *s, int c) {
    while (*s != (char)c) {
        if (*s == '\0') return NULL;
        s++;
    }
    return (char *)s;
}

char *strrchr(const char *s, int c) {
    const char *last = NULL;
    while (*s) {
        if (*s == (char)c) last = s;
        s++;
    }
    if (c == '\0') return (char *)s;
    return (char *)last;
}

char *strstr(const char *haystack, const char *needle) {
    if (*needle == '\0') return (char *)haystack;
    size_t needle_len = strlen(needle);
    while (*haystack) {
        if (strncmp(haystack, needle, needle_len) == 0) return (char *)haystack;
        haystack++;
    }
    return NULL;
}


void *memmove(void *dest, const void *src, size_t n) {
    unsigned char *d = (unsigned char *)dest;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dest;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const unsigned char *p1 = (const unsigned char *)s1;
    const unsigned char *p2 = (const unsigned char *)s2;
    while (n--) {
        if (*p1 != *p2) return *p1 - *p2;
        p1++; p2++;
    }
    return 0;
}

int putchar(int c) {
    char ch = (char)c;
    syn_log(&ch, 1);
    return (unsigned char)ch;
}

int puts(const char *s) {
    size_t len = strlen(s);
    syn_log(s, len);
    syn_log("\n", 1);
    return len + 1;
}

static void print_num(char *buf, size_t *idx, uint64_t num, int base, int is_signed, int is_upper) {
    char tmp[64];
    int i = 0;
    uint64_t n = num;
    int neg = 0;
    
    if (is_signed && (int64_t)n < 0) {
        neg = 1;
        n = (uint64_t)(-(int64_t)n);
    }
    
    if (n == 0) {
        tmp[i++] = '0';
    } else {
        const char *digits = is_upper ? "0123456789ABCDEF" : "0123456789abcdef";
        while (n > 0) {
            tmp[i++] = digits[n % base];
            n /= base;
        }
    }
    
    if (neg) buf[(*idx)++] = '-';
    while (i > 0) buf[(*idx)++] = tmp[--i];
}

int syn_printf(const char *format, ...) {
    char buf[SYN_LOG_MAX_LEN];
    size_t idx = 0;
    va_list args;
    va_start(args, format);
    
    for (const char *p = format; *p != '\0'; p++) {
        if (*p != '%') {
            buf[idx++] = *p;
            if (idx >= SYN_LOG_MAX_LEN - 1) {
                syn_log(buf, idx);
                idx = 0;
            }
            continue;
        }
        
        p++;
        if (*p == '\0') break;
        
        switch (*p) {
            case 'c': {
                char c = (char)va_arg(args, int);
                buf[idx++] = c;
                break;
            }
            case 's': {
                const char *s = va_arg(args, const char *);
                if (!s) s = "(null)";
                size_t len = strlen(s);
                if (idx + len >= SYN_LOG_MAX_LEN) {
                    syn_log(buf, idx);
                    idx = 0;
                }
                memcpy(&buf[idx], s, len);
                idx += len;
                break;
            }
            case 'd':
            case 'i': {
                int64_t num = va_arg(args, int64_t);
                print_num(buf, &idx, (uint64_t)num, 10, 1, 0);
                break;
            }
            case 'u': {
                uint64_t num = va_arg(args, uint64_t);
                print_num(buf, &idx, num, 10, 0, 0);
                break;
            }
            case 'x': {
                uint64_t num = va_arg(args, uint64_t);
                print_num(buf, &idx, num, 16, 0, 0);
                break;
            }
            case 'X': {
                uint64_t num = va_arg(args, uint64_t);
                print_num(buf, &idx, num, 16, 0, 1);
                break;
            }
            case 'p': {
                uint64_t num = (uint64_t)va_arg(args, void *);
                buf[idx++] = '0'; buf[idx++] = 'x';
                print_num(buf, &idx, num, 16, 0, 0);
                break;
            }
            case '%':
                buf[idx++] = '%';
                break;
            default:
                buf[idx++] = '%';
                buf[idx++] = *p;
                break;
        }
        
        if (idx >= SYN_LOG_MAX_LEN - 64) {
            syn_log(buf, idx);
            idx = 0;
        }
    }
    
    va_end(args);
    if (idx > 0) syn_log(buf, idx);
    return idx;
}

int atoi(const char *str) { return (int)atol(str); }

long atol(const char *str) {
    long res = 0;
    int sign = 1;
    while (*str == ' ' || *str == '\t' || *str == '\n') str++;
    if (*str == '-') { sign = -1; str++; } 
    else if (*str == '+') { str++; }
    
    while (*str >= '0' && *str <= '9') {
        res = res * 10 + (*str - '0');
        str++;
    }
    return res * sign;
}
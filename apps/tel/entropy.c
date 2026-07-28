#include <synlibc.h>

/* FNV-1a 64-bit hash для быстрого смешивания энтропии */
#define FNV_OFFSET_BASIS 0xcbf29ce484222325ULL
#define FNV_PRIME        0x100000001b3ULL

static uint64_t entropy_pool = FNV_OFFSET_BASIS;
static bool seeded = false;

/* Смешивание нового значения с пулом энтропии */
static void mix_entropy(uint64_t val) {
    entropy_pool ^= val;
    entropy_pool *= FNV_PRIME;
}

/* Чтение TSC на x86_64 */
static inline uint64_t rdtsc(void) {
    uint32_t lo, hi;
    __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | lo;
}

/* Сбор энтропии из всех доступных источников */
static void gather_entropy(void) {
    /* 1. Системное время и аптайм */
    uint64_t usec = 0, sec = 0;
    syn_getuptime(&usec, &sec);
    mix_entropy(sec);
    mix_entropy(usec);
    mix_entropy(syn_get_ticks());

    /* 2. Состояние системы */
    struct sysinfo s_i;
    if (sysinfo(&s_i) == 0) {
        mix_entropy(s_i.totalram);
        mix_entropy(s_i.freeram);
        mix_entropy(s_i.procs);
        mix_entropy(s_i.uptime);
    }

    /* 3. Адреса стека и кучи (ASLR от Limine) */
    volatile uintptr_t stack_var = (uintptr_t)&stack_var;
    void *heap_ptr = malloc(1);
    if (heap_ptr) {
        mix_entropy((uint64_t)(uintptr_t)heap_ptr);
        free(heap_ptr);
    }
    mix_entropy(stack_var);

    /* 4. RDTSC с jitter для виртуальных сред */
    uint64_t tsc1 = rdtsc();
    for (volatile int i = 0; i < 37; i++) {
        syn_yield();
    }
    uint64_t tsc2 = rdtsc();
    mix_entropy(tsc1 ^ tsc2);

    /* 5. PID/TID текущего процесса */
    mix_entropy((uint64_t)syn_proc_getpid());
    mix_entropy((uint64_t)syn_thread_gettid());
}

/* PRNG на основе xorshift64, инициализируемый из пула */
static uint64_t prng_state = 0;

static uint64_t prng_next(void) {
    uint64_t x = prng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    prng_state = x;
    return x;
}

void init_anon_uuid_generator(void) {
    gather_entropy();
    prng_state = entropy_pool;
    
    /* Разогрев PRNG */
    for (int i = 0; i < 64; i++) {
        prng_next();
    }
    seeded = true;
}

/* Добавление энтропии от HID (вызывать при обработке клавиатуры) */
void add_hid_entropy(uint64_t timestamp, uint8_t keycode) {
    mix_entropy(timestamp);
    mix_entropy(keycode);
    /* Периодически обновлять состояние PRNG из пула */
    prng_state ^= entropy_pool;
}

void generate_anon_uuid(char *out) {
    if (!seeded) {
        init_anon_uuid_generator();
    }

    uint8_t uuid[16];
    for (int i = 0; i < 16; i += 8) {
        uint64_t r = prng_next();
        memcpy(&uuid[i], &r, 8);
    }

    /* UUID v4: версия 4, вариант RFC 4122 */
    uuid[6] = (uuid[6] & 0x0F) | 0x40;
    uuid[8] = (uuid[8] & 0x3F) | 0x80;

    const char hex[] = "0123456789abcdef";
    int pos = 0;
    for (int i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            out[pos++] = '-';
        }
        out[pos++] = hex[(uuid[i] >> 4) & 0x0F];
        out[pos++] = hex[uuid[i] & 0x0F];
    }
    out[pos] = '\0';
}
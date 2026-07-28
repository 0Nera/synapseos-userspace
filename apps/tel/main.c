#include <synlibc.h>

typedef struct {
    uint64_t uptime;
    uint64_t total_ram;
    uint64_t free_ram;
    uint64_t proc_count;
} tel_packet_t;

void generate_anon_uuid(char *out);

static void print_telemetry(const tel_packet_t *pkt) {
    printf("[tel] up=%u tot=%u free=%u procs=%u\n",
           (unsigned long long)pkt->uptime,
           (unsigned long long)pkt->total_ram / 1024 / 1024,
           (unsigned long long)pkt->free_ram  / 1024 / 1024,
           (unsigned long long)pkt->proc_count);
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    printf("[tel] Telemetry daemon started\n");

    struct sysinfo s_i;
    bool sysinfo_ok = true;
    uint64_t usec = 0;
    uint64_t sec = 0;
    const uint64_t interval = 15;
    uint64_t last_sec = 0;
    tel_packet_t pkt = {0};

    /* Первичная проверка sysinfo */
    if (sysinfo(&s_i) != 0) {
        printf("[tel] WARNING: sysinfo unavailable\n");
        sysinfo_ok = false;
    }

    /* Первичная проверка uptime */
    if (syn_getuptime(&usec, &sec) != 0) {
        printf("[tel] FATAL: syn_getuptime unavailable\n");
        return 1;
    }
    last_sec = sec;

    char anon_uuid[37];
    generate_anon_uuid(anon_uuid);
    printf("[tel] Anonymous ID: %s\n", anon_uuid);

    for (;;) {
        /* Ожидание следующего интервала */
        while ((sec - last_sec) < interval) {
            if (syn_getuptime(&usec, &sec) != 0) {
                printf("[tel] FATAL: syn_getuptime failed at runtime\n");
                return 1;
            }

            /* Мягкий yield, чтобы не жрать CPU */
            for (int i = 0; i < 100; i++) {
                syn_yield();
            }
        }

        last_sec = sec;

        /* Сбор телеметрии */
        if (sysinfo_ok) {
            if (sysinfo(&s_i) != 0) {
                printf("[tel] WARNING: sysinfo failed, disabling\n");
                sysinfo_ok = false;
            } else {
                pkt.uptime = s_i.uptime;
                pkt.total_ram = s_i.totalram;
                pkt.free_ram = s_i.freeram;
                pkt.proc_count = s_i.procs;

                print_telemetry(&pkt);
            }
        }

        syn_yield();
    }

    return 0;
}
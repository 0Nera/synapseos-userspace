// apps/synfetch/main.c
// Synfetch - Neofetch clone for SynapseOS
/*
    int main(void *arg) - entry point of the program, calls synfetch().
*/
#include <synlibc.h>

// ASCII Logo SynapseOS
static const char *logo_lines[] = {
    "                                                    Y                                               ",
    "                                               YQOOOOOOQW                                           ",
    "                                              QOOQUWYUQOOOY                                         ",
    "                                             QOQY      YQOQY                                        ",
    "                                            WOOW        WOOW                                        ",
    "                                            WOOU        WOOW                                        ",
    "                                             SOOU      WOOS                                         ",
    "                                              UOOOQSSQOOOUY                                         ",
    "                                                YSOOOOQY                                            ",
    "                                                  WOOS                                              ",
    "                                                  UOOS                                              ",
    "                                                  WOOS                                              ",
    "                                                  UOOS                                              ",
    "                                                  WOOQY                                             ",
    "                                                  UOOOOOOQW                                         ",
    "                                           Y         YUQOOOOSY                                      ",
    "                                         WQOQY           YSOOOW                                     ",
    "                                        YOOOW     YUUW     YOOOU                                    ",
    "                                        OOOW   WQOOOOOOOW   YQOOW                                   ",
    "                                       UOOS   YOOOOOOOOOOU   UOOS                                   ",
    "                                       SOOU   UOOOOOOOOOOO   WOOSY                                  ",
    "                                       UOOS   WOOOOOOOOOOS   WOOS                                   ",
    "                                       YOOOY   UOOOOOOOOS    SOOW                                   ",
    "                                       WOOOOY    WQOOQUY    SOOOW                                   ",
    "                                    WQOOOOOOOU            WOOOOOOOQWY       YYYWYY                  ",
    "                   YYWYY         UQOOOOSY YQOOOQUY     WSOOOOW YSOOOOQU   SQOOOOOOOQU               ",
    "               YSOOOOOOOOOSY YUOOOOOSY      YSOOOOOOOOOOOOQY      YSOOOOOOOQW     UOOOY             ",
    "             YQOOOUWYYYWSOOOOOOOQUY            YWWUSSUUWY            YUOOOW         SOOY            ",
    "            WOOOY         WOOOU                                        OOS           OOU            ",
    "            QOOY           WOOQ                                        OOU           OOU            ",
    "           YOOU             SOOY                                       WOOY         UOOW            ",
    "           YOOS             SOO                                         UOOSY     WQOOW             ",
    "            QOOW           WOOQ                                          YQOOOOOOOOOU               ",
    "            YOOOW         UOOQY                                             YUUSUW                  ",
    "              SOOOQUWYWUQOOOS                                                                       ",
    "               YUQOOOOOOOQU                                                                         ",
    "                   YYYY                                                                             ",
    NULL
};

static void print_info_line(const char *label, const char *value) {
    syn_printf("  %s %s\n", label, value);
}

void synfetch(void) {
    struct utsname u;
    struct sysinfo si;
    char mem_buf[64];
    
    bool has_uname = (uname(&u) == 0);
    bool has_sysinfo = (sysinfo(&si) == 0);

    syn_printf("\n");
    for (int i = 0; logo_lines[i] != NULL; i++) {
        syn_printf("%s\n", logo_lines[i]);
    }
    syn_printf("\n");

    syn_printf("Synfetch for SynapseOS\n");
    syn_printf("------------------------\n");

    if (has_uname) {
        print_info_line("OS:          ", u.sysname);
        print_info_line("Kernel:      ", u.release);
        print_info_line("Arch:        ", u.machine);
    } else {
        print_info_line("OS:          ", "SynapseOS");
        print_info_line("Kernel:      ", "Unknown");
        print_info_line("Arch:        ", "x86_64");
    }

    if (has_sysinfo) {
        unsigned long total_mb = (si.totalram * si.mem_unit) / (1024 * 1024);
        int pos = 0;
        if (total_mb == 0) {
            mem_buf[pos++] = '0';
        } else {
            char tmp[20];
            int tpos = 0;
            unsigned long val = total_mb;
            while (val > 0) {
                tmp[tpos++] = '0' + (val % 10);
                val /= 10;
            }
            while (tpos > 0) mem_buf[pos++] = tmp[--tpos];
        }
        mem_buf[pos++] = ' ';
        mem_buf[pos++] = 'M';
        mem_buf[pos++] = 'B';
        mem_buf[pos] = '\0';
        
        print_info_line("Memory:      ", mem_buf);
        print_info_line("Uptime:      ", "Running");
    } else {
        print_info_line("Memory:      ", "N/A");
    }

    print_info_line("Shell:       ", "SynShell");
    print_info_line("Terminal:    ", "SynTerminal");
    syn_printf("\n");
}

int main(void *arg) {
    (void)arg;
    synfetch();
    return 0;
}
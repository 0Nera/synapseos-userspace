#include <synlibc.h>
#include <ini.h>

void parse_setup() {
    ini_file_t *ini = ini_parse("/root/settings.ini");
    if (!ini) {
        syn_printf("[init] Failed to parse /root/settings.ini\n");
        return;
    }
    
    const char *domain = ini_get(ini, "System", "Domain");
    const char *hostname = ini_get(ini, "System", "Hostname");
    int telemetry = ini_get_int(ini, "Telemetry", "Telemetry", 0);

    if (domain) {
        syn_printf("[init] Domain: %s\n", domain);
    } else {
        syn_printf("[init] Domain not found in settings.ini\n");
    }
    
    if (hostname) {
        syn_printf("[init] Hostname: %s\n", hostname);
    } else {
        syn_printf("[init] Hostname not found in settings.ini\n");
    }

    if (telemetry == 1) {
        syn_printf("[init] Telemetry: enabled\n");
        syn_run_app("/root/apps/tel");
    }

    ini_free(ini);
}

int main(int argc, char **argv) {
    syn_printf("[init] argc: %d, argv: %x\n", argc, argv);
    for (int i = 0; i < argc; i++) {
        syn_printf("[init] argv[%d]: %s\n", argc, argv[i]);
    }
    syn_printf("[init] tid: %u pid: %u\n", syn_thread_gettid(), syn_proc_getpid());
    parse_setup();

    struct utsname uname_test;
    uname(&uname_test);
    syn_printf("[init] sysname: %s, node: %s, %s\n", uname_test.sysname, uname_test.nodename, uname_test.domainname);
    syn_printf("[init] release: %s, version: %s\n", uname_test.release, uname_test.version);
    syn_printf("[init] machine: %s\n", uname_test.machine);

    syn_printf("[init] sysinfo test\n");
    struct sysinfo info;
    sysinfo(&info);

    syn_printf("[init] total: %ukb used: %ukb\n", info.totalram / 1024, info.freeram / 1024);
    //syn_run_app("/root/apps/shell");
    syn_printf("[init] fin\n");
    for (;;) {
        syn_yield();
    }
}
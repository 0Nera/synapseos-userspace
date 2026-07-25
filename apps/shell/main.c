// apps/shell/main.c
// SynShell — command line interface for SynapseOS

#include <synlibc.h>
#include <ini.h>

#define CMD_BUF_SIZE 256
#define HISTORY_SIZE 16

static char kbd_getchar(void) {
    kbd_event_t ev;
    for (;;) {
        if (syn_kbd_has_event()) {
            if (syn_kbd_read_event(&ev) == KBD_OK && ev.is_pressed) {
                /* Ctrl+C */
                if ((ev.modifiers & (KBD_MOD_LCTRL | KBD_MOD_RCTRL)) &&
                    ev.keycode == 'C') {
                    return 0x03;
                }
                /* Ctrl+D (EOF) */
                if ((ev.modifiers & (KBD_MOD_LCTRL | KBD_MOD_RCTRL)) &&
                    ev.keycode == 'D') {
                    return 0x04;
                }

                if (ev.keycode == VK_ENTER)     return '\n';
                if (ev.keycode == VK_BACKSPACE) return '\b';
                if (ev.keycode == VK_TAB)       return '\t';

                bool shift = (ev.modifiers & (KBD_MOD_LSHIFT | KBD_MOD_RSHIFT)) != 0;
                bool caps  = (ev.modifiers & KBD_MOD_CAPSLOCK) != 0;

                if (ev.keycode >= 'A' && ev.keycode <= 'Z') {
                    char c = (char)ev.keycode;
                    if (!(shift ^ caps)) c += 32;
                    return c;
                }

                if (ev.keycode == ' ') return ' ';

                if (ev.keycode >= 32 && ev.keycode < 127) {
                    if (shift) {
                        switch (ev.keycode) {
                            case '1': return '!'; case '2': return '@';
                            case '3': return '#'; case '4': return '$';
                            case '5': return '%'; case '6': return '^';
                            case '7': return '&'; case '8': return '*';
                            case '9': return '('; case '0': return ')';
                            case '-': return '_'; case '=': return '+';
                            case '[': return '{'; case ']': return '}';
                            case '\\': return '|'; case ';': return ':';
                            case '\'': return '"'; case ',': return '<';
                            case '.': return '>'; case '/': return '?';
                            case '`': return '~';
                        }
                    }
                    return (char)ev.keycode;
                }
            }
        }
        syn_yield();
    }
}

static void shell_resolve_path(const char *input, char *out, size_t out_size) {
    if (!input || *input == '\0' ||
        (input[0] == '.' && input[1] == '\0')) {
        if (syn_vfs_getcwd(out, out_size) != 0) {
            out[0] = '/'; out[1] = '\0';
        }
        return;
    }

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
    if (i > 0 && out[i - 1] != '/' && i < out_size - 1) {
        out[i++] = '/';
    }
    size_t j = 0;
    while (input[j] && i < out_size - 1) { out[i++] = input[j++]; }
    out[i] = '\0';
}

static bool shell_read_line(char *buf, size_t size) {
    size_t pos = 0;
    for (;;) {
        char c = kbd_getchar();

        if (c == 0x03) {
            // Ctrl+C
            syn_printf("^C\n");
            buf[0] = '\0';
            return true;
        }

        if (c == 0x04) {
            // Ctrl+D
            if (pos == 0) {
                return false;
            }
            continue;
        }

        if (c == '\n') {
            syn_printf("\n");
            break;
        }

        if (c == '\b' || c == 127) {
            if (pos > 0) {
                pos--;
                syn_printf("\b \b");
            }
            continue;
        }

        if (c == '\t') {
            for (int t = 0; t < 4 && pos < size - 1; t++) {
                buf[pos++] = ' ';
                syn_printf(" ");
            }
            continue;
        }

        if (c >= 32 && c < 127 && pos < size - 1) {
            buf[pos++] = c;
            char tmp[2] = { c, '\0' };
            syn_printf("%s", tmp);
        }
    }
    buf[pos] = '\0';
    return true;
}

static void cmd_help(void) {
    syn_printf("Commands:\n");
    syn_printf("  help          This help\n");
    syn_printf("  ls [dir]      List directory\n");
    syn_printf("  cd <dir>      Change directory\n");
    syn_printf("  pwd           Print working directory\n");
    syn_printf("  cat <file>    Print file contents\n");
    syn_printf("  run <app>     Run application\n");
    syn_printf("  sysinfo       System information\n");
    syn_printf("  echo <text>   Print text\n");
    syn_printf("  exit          Exit shell\n");
    syn_printf("  Ctrl+C        Cancel current line\n");
    syn_printf("  Ctrl+D        Exit shell\n");
}

static void cmd_ls(const char *path) {
    char resolved[256];
    shell_resolve_path(path, resolved, sizeof(resolved));

    size_t buf_size = 16384;
    char *tmp = (char *)malloc(buf_size);
    if (!tmp) {
        syn_printf("ls: out of memory\n");
        return;
    }

    int fd = syn_vfs_open(resolved, O_RDONLY | O_DIRECTORY, 0);
    if (fd < 0 && path && *path) {
        fd = syn_vfs_open(path, O_RDONLY | O_DIRECTORY, 0);
    }
    if (fd < 0) {
        syn_printf("ls: cannot open '%s'\n", (path && *path) ? path : ".");
        free(tmp);
        return;
    }

    int ret = syn_vfs_readdir(fd, tmp, &buf_size);
    if (ret < 0) {
        syn_printf("ls: readdir failed\n");
        syn_vfs_close(fd);
        free(tmp);
        return;
    }

    size_t off = 0;
    while (off < buf_size) {
        struct dirent *ent = (struct dirent *)(tmp + off);
        if (ent->d_reclen == 0) break;

        const char *tag = "????";
        switch (ent->d_type) {
            case DT_DIR: tag = "DIR "; break;
            case DT_REG: tag = "FILE"; break;
            case DT_LNK: tag = "LINK"; break;
        }
        syn_printf("[%s] %s\n", tag, ent->d_name);
        off += ent->d_reclen;
    }

    syn_vfs_close(fd);
    free(tmp);
}

static void cmd_cat(const char *path) {
    if (!path || *path == '\0') {
        syn_printf("Usage: cat <file>\n");
        return;
    }

    char resolved[256];
    shell_resolve_path(path, resolved, sizeof(resolved));

    int fd = syn_vfs_open(resolved, O_RDONLY, 0);
    if (fd < 0) {
        fd = syn_vfs_open(path, O_RDONLY, 0);
    }
    if (fd < 0) {
        syn_printf("cat: cannot open '%s'\n", path);
        return;
    }

    char buf[512];
    ssize_t n;
    while ((n = syn_vfs_read(fd, buf, sizeof(buf) - 1)) > 0) {
        buf[n] = '\0';
        syn_printf("%s", buf);
    }
    syn_printf("\n");
    syn_vfs_close(fd);
}

static void cmd_sysinfo(void) {
    struct utsname u;
    if (uname(&u) == 0) {
        syn_printf("OS:      %s %s\n", u.sysname, u.release);
        syn_printf("Node:    %s\n", u.nodename);
        syn_printf("Machine: %s\n", u.machine);
    }
    struct sysinfo info;
    if (sysinfo(&info) == 0) {
        syn_printf("Uptime:  %u sec\n", info.uptime);
        syn_printf("RAM:     %u KB total, %u KB free\n",
                   info.totalram / 1024, info.freeram / 1024);
    }
}

static void cmd_run(const char *args) {
    if (!args || *args == '\0') {
        syn_printf("Usage: run <app>\n");
        return;
    }

    int ret = syn_run_app(args);

    if (ret != 0) {
        char resolved[256];
        shell_resolve_path(args, resolved, sizeof(resolved));
        ret = syn_run_app(resolved);
    }

    if (ret != 0) {
        char app_path[256];
        const char *prefix = "/root/apps/";
        size_t i = 0;
        while (prefix[i] && i < sizeof(app_path) - 1) {
            app_path[i] = prefix[i]; i++;
        }
        size_t j = 0;
        while (args[j] && i < sizeof(app_path) - 1) {
            app_path[i++] = args[j++];
        }
        app_path[i] = '\0';
        ret = syn_run_app(app_path);
    }

    if (ret != 0) {
        syn_printf("run: failed to run '%s' (code %d)\n", args, ret);
    }
}

static void shell_execute(char *line) {
    while (*line == ' ') line++;
    if (*line == '\0') return;

    char *cmd  = line;
    char *args = strchr(line, ' ');
    if (args) {
        *args = '\0';
        args++;
        while (*args == ' ') args++;
    } else {
        args = "";
    }

    if (strcmp(cmd, "help") == 0) {
        cmd_help();
    } else if (strcmp(cmd, "echo") == 0) {
        syn_printf("%s\n", args);
    } else if (strcmp(cmd, "pwd") == 0) {
        char cwd[256];
        if (syn_vfs_getcwd(cwd, sizeof(cwd)) == 0) {
            syn_printf("%s\n", cwd);
        } else {
            syn_printf("pwd: failed\n");
        }
    } else if (strcmp(cmd, "cd") == 0) {
        if (*args == '\0') {
            syn_printf("Usage: cd <dir>\n");
        } else {
            char resolved[256];
            shell_resolve_path(args, resolved, sizeof(resolved));
            if (syn_vfs_chdir(resolved) != 0 && syn_vfs_chdir(args) != 0) {
                syn_printf("cd: %s: no such directory\n", args);
            }
        }
    } else if (strcmp(cmd, "ls") == 0) {
        cmd_ls(args);
    } else if (strcmp(cmd, "cat") == 0) {
        cmd_cat(args);
    } else if (strcmp(cmd, "run") == 0 || strcmp(cmd, "exec") == 0) {
        cmd_run(args);
    } else if (strcmp(cmd, "sysinfo") == 0) {
        cmd_sysinfo();
    } else if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "shutdown") == 0) {
        syn_printf("Bye.\n");
        syn_proc_exit(0);
    } else {
        syn_printf("%s: command not found\n", cmd);
    }
}

static void shell_loop(void) {
    char cmd_buf[CMD_BUF_SIZE];

    syn_printf("\n");
    syn_printf("SynShell v0.0.4 — type 'help' for commands.\n\n");

    for (;;) {
        char cwd[64];
        if (syn_vfs_getcwd(cwd, sizeof(cwd)) != 0) {
            strcpy(cwd, "?");
        }
        syn_printf("[%s] $ ", cwd);

        if (!shell_read_line(cmd_buf, sizeof(cmd_buf))) {
            syn_printf("exit\n");
            syn_proc_exit(0);
        }

        shell_execute(cmd_buf);
    }
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    shell_loop();
    return 0;
}
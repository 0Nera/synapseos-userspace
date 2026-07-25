#include <synlibc.h>
#include <vgpu.h>
#include <dev/hid.h>

#define DOOM_IMPLEMENTATION
#include "PureDOOM.h"

#define DOOM_WIDTH  320
#define DOOM_HEIGHT 200

static uint8_t *wad_buffer = NULL;
static size_t wad_size = 0;

typedef struct {
    size_t offset;
} wad_file_t;

static void *open_fn(const char *filename, const char *mode) {
    (void)mode;
    
    if (strcmp(filename, "/.doomrc") == 0 || strcmp(filename, ".doomrc") == 0 ||
        strcmp(filename, "/default.cfg") == 0 || strcmp(filename, "default.cfg") == 0) {
        return NULL;
    }
    
    if (strstr(filename, "doom2.wad") == NULL) {
        syn_printf("[DOOM] Ignoring open request for non-WAD file: %s\n", filename);
        return NULL;
    }
    
    wad_file_t *f = (wad_file_t *)malloc(sizeof(wad_file_t));
    if (!f) {
        syn_printf("[DOOM] Out of memory for file handle\n");
        return NULL;
    }
    f->offset = 0;
    return (void *)f;
}

static void close_fn(void *handle) {
    if (handle) {
        free(handle);
    }
}

static int read_fn(void *handle, void *buf, int count) {
    wad_file_t *f = (wad_file_t *)handle;
    if (!f || !wad_buffer || count <= 0) return -1;
    
    if (f->offset >= wad_size) return 0; // EOF
    
    size_t available = wad_size - f->offset;
    size_t to_read = (size_t)count;
    if (to_read > available) to_read = available;
    
    memcpy(buf, wad_buffer + f->offset, to_read);
    f->offset += to_read;
    
    return (int)to_read;
}

static int write_fn(void *handle, const void *buf, int count) {
    (void)handle; (void)buf; (void)count;
    return -1; // WAD read-only
}

static int seek_fn(void *handle, int offset, doom_seek_t origin) {
    wad_file_t *f = (wad_file_t *)handle;
    if (!f) return -1;
    
    long long new_offset = (long long)f->offset;
    
    // DOOM_SEEK_SET=0, DOOM_SEEK_CUR=1, DOOM_SEEK_END=2
    switch (origin) {
        case 0: // SEEK_SET
            new_offset = offset;
            break;
        case 1: // SEEK_CUR
            new_offset += offset;
            break;
        case 2: // SEEK_END
            new_offset = (long long)wad_size + offset;
            break;
        default:
            return -1;
    }
    
    if (new_offset < 0) new_offset = 0;
    if (new_offset > (long long)wad_size) new_offset = (long long)wad_size;
    
    f->offset = (size_t)new_offset;
    return 0;
}

static int tell_fn(void *handle) {
    wad_file_t *f = (wad_file_t *)handle;
    if (!f) return -1;
    return (int)f->offset;
}

static int eof_fn(void *handle) {
    wad_file_t *f = (wad_file_t *)handle;
    if (!f) return 1;
    return (f->offset >= wad_size) ? 1 : 0;
}

static void print_fn(const char *str) {
    syn_log(str, strlen(str));
}

static void *malloc_fn(int size) {
    return malloc((size_t)size);
}

static void free_fn(void *ptr) {
    free(ptr);
}

static void gettime_fn(int *sec, int *usec) {
    syn_getuptime((uint64_t *)usec, (uint64_t *)sec);
}

static char *getenv_fn(const char *var) {
    (void)var;
    return "";
}

static void exit_fn(int code) {
    syn_printf("[DOOM] exit(%d)\n", code);
    if (wad_buffer) {
        free(wad_buffer);
        wad_buffer = NULL;
    }
    syn_proc_exit(code);
}

static int vk_to_doom_key(uint16_t vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        return (vk >= 'A' && vk <= 'Z') ? (vk - 'A' + 'a') : vk;
    }
    switch (vk) {
        case '-': return '-'; case '=': return '=';
        case '[': return '['; case ']': return ']';
        case ';': return ';'; case '\'': return '\'';
        case '`': return '`'; case '\\': return '\\';
        case ',': return ','; case '.': return '.';
        case '/': return '/'; case '*': return '*';
        case '+': return '+';
        
        case VK_ESCAPE:    return DOOM_KEY_ESCAPE;
        case VK_TAB:       return DOOM_KEY_TAB;
        case VK_ENTER:     return DOOM_KEY_ENTER;
        case VK_BACKSPACE: return DOOM_KEY_BACKSPACE;
        case VK_LSHIFT:
        case VK_RSHIFT:    return DOOM_KEY_SHIFT;
        case VK_LCTRL:
        case VK_RCTRL:     return DOOM_KEY_CTRL;
        case VK_LALT:
        case VK_RALT:      return DOOM_KEY_ALT;
        case VK_UP:        return DOOM_KEY_UP_ARROW;
        case VK_DOWN:      return DOOM_KEY_DOWN_ARROW;
        case VK_LEFT:      return DOOM_KEY_LEFT_ARROW;
        case VK_RIGHT:     return DOOM_KEY_RIGHT_ARROW;
        case VK_F1:  return DOOM_KEY_F1;
        case VK_F2:  return DOOM_KEY_F2;
        case VK_F3:  return DOOM_KEY_F3;
        case VK_F4:  return DOOM_KEY_F4;
        case VK_F5:  return DOOM_KEY_F5;
        case VK_F6:  return DOOM_KEY_F6;
        case VK_F7:  return DOOM_KEY_F7;
        case VK_F8:  return DOOM_KEY_F8;
        case VK_F9:  return DOOM_KEY_F9;
        case VK_F11: return DOOM_KEY_F11;
        case VK_F12: return DOOM_KEY_F12;
        case ' ': return DOOM_KEY_SPACE;
    }
    return 0;
}

static void rgba_to_xrgb(uint32_t *orig_buf, uint32_t *new_buf, uint64_t w, uint64_t h) {
    uint64_t total = w * h;
    for (uint64_t i = 0; i < total; i++) {
        uint32_t p = orig_buf[i];
        uint8_t r = (p >> 0) & 0xFF;
        uint8_t g = (p >> 8) & 0xFF;
        uint8_t b = (p >> 16) & 0xFF;
        new_buf[i] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
    }
}

int main(int argc, char **argv) {
    syn_printf("[DOOM] argc: %d, argv: %x\n", argc, argv);

    syn_printf("[DOOM] Starting...\n");
    
    const char *wad_path = "/root/assets/doom2.wad";
    syn_printf("[DOOM] Loading WAD into RAM: %s\n", wad_path);
    
    int wad_fd = syn_vfs_open(wad_path, O_RDONLY, 0);
    if (wad_fd < 0) {
        syn_printf("[DOOM] ERROR: Failed to open WAD file!\n");
        syn_proc_exit(1);
    }
    
    off_t wad_end = syn_vfs_seek(wad_fd, 0, SEEK_END);
    if (wad_end < 0) {
        syn_printf("[DOOM] ERROR: Failed to seek WAD file!\n");
        syn_vfs_close(wad_fd);
        syn_proc_exit(1);
    }
    wad_size = (size_t)wad_end;
    syn_vfs_seek(wad_fd, 0, SEEK_SET);
    
    wad_buffer = (uint8_t *)malloc(wad_size);
    if (!wad_buffer) {
        syn_printf("[DOOM] ERROR: Out of memory for WAD (%u bytes)!\n", wad_size);
        syn_vfs_close(wad_fd);
        syn_proc_exit(1);
    }
    
    size_t read_total = 0;
    while (read_total < wad_size) {
        ssize_t r = syn_vfs_read(wad_fd, wad_buffer + read_total, wad_size - read_total);
        if (r <= 0) {
            syn_printf("[DOOM] ERROR: Failed to read WAD file!\n");
            free(wad_buffer);
            wad_buffer = NULL;
            syn_vfs_close(wad_fd);
            syn_proc_exit(1);
        }
        read_total += (size_t)r;
    }
    syn_vfs_close(wad_fd);
    syn_printf("[DOOM] WAD loaded successfully: %u bytes\n", wad_size);

    struct syn_vgpu_info vinfo;
    if (syn_vgpu_get_info(&vinfo) != 0) {
        syn_printf("[DOOM] ERROR: VGPU not available!\n");
        syn_proc_exit(1);
    }
    syn_printf("[DOOM] Screen: %ux%u, %ubpp\n", vinfo.width, vinfo.height, vinfo.bpp);

    uint32_t win_w = DOOM_WIDTH;
    uint32_t win_h = DOOM_HEIGHT;
    uint32_t win_x = (vinfo.width  > win_w) ? (vinfo.width  - win_w) / 2 : 0;
    uint32_t win_y = (vinfo.height > win_h) ? (vinfo.height - win_h) / 2 : 0;
    
    int win_id = syn_vgpu_alloc_window(win_x, win_y, win_w, win_h);
    if (win_id < 0) {
        syn_printf("[DOOM] ERROR: Failed to alloc VGPU window!\n");
        syn_proc_exit(1);
    }
    syn_printf("[DOOM] Window %d allocated at (%u,%u) %ux%u\n",
               win_id, win_x, win_y, win_w, win_h);

    uint32_t *xrgb_buf = (uint32_t *)malloc(DOOM_WIDTH * DOOM_HEIGHT * sizeof(uint32_t));
    if (!xrgb_buf) {
        syn_printf("[DOOM] ERROR: Out of memory for XRGB buffer!\n");
        syn_proc_exit(1);
    }

    doom_set_print(print_fn);
    doom_set_malloc(malloc_fn, free_fn);
    doom_set_gettime(gettime_fn);
    doom_set_getenv(getenv_fn);
    doom_set_exit(exit_fn);
    doom_set_file_io(open_fn, close_fn, read_fn, write_fn, seek_fn, tell_fn, eof_fn);

    char **temp_argv = malloc(3 * sizeof(char*));
    temp_argv[0] = malloc(11);
    strcpy(temp_argv[0], "/root/doom");
    temp_argv[1] = malloc(26);
    strcpy(temp_argv[1], "/root/assets/doom2.wad");
    temp_argv[2] = NULL;

    syn_printf("[DOOM] doom_init(%u, %p, %u)\n", 2, (void*)temp_argv, DOOM_FLAG_HIDE_MOUSE_OPTIONS);
    doom_init(2, temp_argv, DOOM_FLAG_HIDE_MOUSE_OPTIONS);
    syn_printf("[DOOM] Initialized. Entering main loop...\n");

    while (1) {
        kbd_event_t ev;
        while (syn_kbd_has_event()) {
            if (syn_kbd_read_event(&ev) == KBD_OK) {
                int dk = vk_to_doom_key(ev.keycode);
                if (dk != 0) {
                    if (ev.is_pressed) doom_key_down(dk);
                    else               doom_key_up(dk);
                }
            }
        }
        
        doom_update();
        
        uint32_t *rgba_buf = (uint32_t *)doom_get_framebuffer(4 /* RGBA */);
        if (rgba_buf) {
            rgba_to_xrgb(rgba_buf, xrgb_buf, DOOM_WIDTH, DOOM_HEIGHT);
            syn_vgpu_blit(win_id, 0, 0, DOOM_WIDTH, DOOM_HEIGHT, xrgb_buf);
        }
    }

    if (xrgb_buf) {free(xrgb_buf);}
    if (wad_buffer) {free(wad_buffer);}
    syn_vgpu_free_window(win_id);
    syn_proc_exit(0);
    return 0;
}
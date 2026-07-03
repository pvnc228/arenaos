#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ----------------------------------------------------------------------------
// VGA Text Mode Definitions
// ----------------------------------------------------------------------------
enum vga_color {
	VGA_COLOR_BLACK = 0, VGA_COLOR_BLUE = 1, VGA_COLOR_GREEN = 2, VGA_COLOR_CYAN = 3,
	VGA_COLOR_RED = 4, VGA_COLOR_MAGENTA = 5, VGA_COLOR_BROWN = 6, VGA_COLOR_LIGHT_GREY = 7,
	VGA_COLOR_DARK_GREY = 8, VGA_COLOR_LIGHT_BLUE = 9, VGA_COLOR_LIGHT_GREEN = 10,
	VGA_COLOR_LIGHT_CYAN = 11, VGA_COLOR_LIGHT_RED = 12, VGA_COLOR_LIGHT_MAGENTA = 13,
	VGA_COLOR_LIGHT_BROWN = 14, VGA_COLOR_WHITE = 15,
};
static inline uint8_t vga_entry_color(enum vga_color fg, enum vga_color bg) { return fg | bg << 4; }
static inline uint16_t vga_entry(unsigned char uc, uint8_t color) { return (uint16_t) uc | (uint16_t) color << 8; }
static const size_t VGA_WIDTH = 80;
static const size_t VGA_HEIGHT = 25;
uint16_t* terminal_buffer = (uint16_t*) 0xB8000;
size_t terminal_row;
size_t terminal_column;
uint8_t terminal_color;

// ----------------------------------------------------------------------------
// Built-in Libc Replacements
// ----------------------------------------------------------------------------
size_t strlen(const char* str) {
	size_t len = 0; while (str[len]) len++; return len;
}
int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) { s1++; s2++; }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}
void* memcpy(void* dest, const void* src, size_t count) {
    uint8_t* d = (uint8_t*)dest; const uint8_t* s = (const uint8_t*)src;
    while (count--) *d++ = *s++; return dest;
}
void* memset(void* dest, int val, size_t count) {
    uint8_t* ptr = (uint8_t*)dest; while (count--) *ptr++ = val; return dest;
}
char* strcpy(char* dest, const char* src) {
    char* d = dest; while ((*d++ = *src++)); return dest;
}
char* strchr(const char* str, int c) {
    while (*str) { if (*str == c) return (char*)str; str++; }
    return NULL;
}
static inline uint8_t inb(uint16_t port) {
    uint8_t ret; __asm__ __volatile__("inb %1, %0" : "=a"(ret) : "Nd"(port)); return ret;
}

// ----------------------------------------------------------------------------
// State Machine & RAMFS
// ----------------------------------------------------------------------------
enum SystemState { STATE_SHELL, STATE_GUI, STATE_NANO, STATE_TOP, STATE_MC };
enum SystemState current_state = STATE_SHELL;

#define MAX_FILES 16
#define FILE_SIZE 2048
struct File {
    bool used;
    char name[32];
    char content[FILE_SIZE];
    int size;
};
struct File ramfs[MAX_FILES];

// ----------------------------------------------------------------------------
// Graphics Primitives
// ----------------------------------------------------------------------------
void terminal_putchar(char c) {
	if (c == '\n') {
		terminal_column = 0;
		if (++terminal_row == VGA_HEIGHT) terminal_row = 0;
		return;
	} else if (c == '\b') {
        if (terminal_column > 0) {
            terminal_column--;
            terminal_buffer[terminal_row * VGA_WIDTH + terminal_column] = vga_entry(' ', terminal_color);
        }
        return;
    }
	const size_t index = terminal_row * VGA_WIDTH + terminal_column;
	terminal_buffer[index] = vga_entry(c, terminal_color);
	if (++terminal_column == VGA_WIDTH) {
		terminal_column = 0;
		if (++terminal_row == VGA_HEIGHT) terminal_row = 0;
	}
}
void terminal_writestring(const char* data) {
	for (size_t i = 0; i < strlen(data); i++) terminal_putchar(data[i]);
}
void terminal_initialize(void) {
	terminal_row = 0; terminal_column = 0;
	terminal_color = vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
	for (size_t y = 0; y < VGA_HEIGHT; y++) {
		for (size_t x = 0; x < VGA_WIDTH; x++) {
			terminal_buffer[y * VGA_WIDTH + x] = vga_entry(' ', terminal_color);
		}
	}
}
void draw_rect(int x, int y, int w, int h, uint8_t color, char c) {
    for (int i = 0; i < h; i++) {
        for (int j = 0; j < w; j++) {
            if (y + i >= 0 && y + i < (int)VGA_HEIGHT && x + j >= 0 && x + j < (int)VGA_WIDTH) {
                terminal_buffer[(y + i) * VGA_WIDTH + (x + j)] = vga_entry(c, color);
            }
        }
    }
}
void draw_string(int x, int y, uint8_t color, const char* str) {
    int i = 0;
    while (str[i]) {
        if (x + i >= 0 && x + i < (int)VGA_WIDTH && y >= 0 && y < (int)VGA_HEIGHT) {
            terminal_buffer[y * VGA_WIDTH + (x + i)] = vga_entry(str[i], color);
        }
        i++;
    }
}

// ----------------------------------------------------------------------------
// Task Manager (top) Emulator
// ----------------------------------------------------------------------------
void render_top() {
    draw_rect(0, 0, VGA_WIDTH, VGA_HEIGHT, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), ' ');
    draw_string(0, 0, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK), "top - 12:00:00 up 1 min,  1 user,  load average: 0.00, 0.00, 0.00");
    draw_string(0, 1, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "Tasks:   4 total,   1 running,   3 sleeping,   0 stopped,   0 zombie");
    draw_string(0, 2, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "%Cpu(s):  0.0 us,  0.0 sy,  0.0 ni, 100.0 id,  0.0 wa,  0.0 hi,  0.0 si,  0.0 st");
    draw_string(0, 3, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "MiB Mem :     16.0 total,      9.2 free,      2.1 used,      4.7 buff/cache");
    draw_string(0, 4, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "MiB Swap:      0.0 total,      0.0 free,      0.0 used.     11.3 avail Mem ");
    
    // Header
    draw_rect(0, 6, VGA_WIDTH, 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), ' ');
    draw_string(0, 6, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), "  PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND");
    
    // Fake Process List
    draw_string(0, 7, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "    1 root      20   0    1024      4      0 S   0.0   0.1   0:00.01 init");
    draw_string(0, 8, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "    2 root      20   0       0      0      0 S   0.0   0.0   0:00.00 kthreadd");
    draw_string(0, 9, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), "    3 root      20   0    2048    120      0 S   0.0   2.3   0:00.05 shell");
    draw_string(0, 10, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK),     "    4 root      20   0    1500     50      0 R 100.0   1.2   0:00.01 top");
    
    draw_string(0, 24, vga_entry_color(VGA_COLOR_DARK_GREY, VGA_COLOR_BLACK), "Press 'q' or 'ESC' to quit.");
}

// ----------------------------------------------------------------------------
// File Explorer (Midnight Commander Clone)
// ----------------------------------------------------------------------------
int mc_selected = 0;
int mc_total_files = 0;
int mc_file_indices[MAX_FILES];

void render_mc() {
    draw_rect(0, 0, VGA_WIDTH, VGA_HEIGHT, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), ' ');
    draw_string(VGA_WIDTH/2 - 10, 0, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_CYAN), " Midnight Commander ");
    
    draw_rect(0, 1, VGA_WIDTH/2, VGA_HEIGHT-3, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), ' ');
    draw_rect(VGA_WIDTH/2, 1, VGA_WIDTH/2, VGA_HEIGHT-3, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), ' ');
    
    // Gather files
    mc_total_files = 0;
    for(int i = 0; i < MAX_FILES; i++) {
        if (ramfs[i].used) {
            mc_file_indices[mc_total_files++] = i;
        }
    }
    
    // Draw Left Panel
    draw_string(2, 1, vga_entry_color(VGA_COLOR_BROWN, VGA_COLOR_BLUE), " Name ");
    int y = 2;
    for (int i = 0; i < mc_total_files; i++) {
        uint8_t color = (i == mc_selected) ? vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_CYAN) : vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
        if (i == mc_selected) {
            draw_rect(1, y, (VGA_WIDTH/2)-2, 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_CYAN), ' ');
        }
        draw_string(2, y, color, ramfs[mc_file_indices[i]].name);
        y++;
    }
    if (mc_total_files == 0) draw_string(2, 2, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE), "(Empty Directory)");

    // Draw Right Panel (Static properties)
    draw_string(VGA_WIDTH/2 + 2, 1, vga_entry_color(VGA_COLOR_BROWN, VGA_COLOR_BLUE), " Information ");
    if (mc_total_files > 0) {
        struct File* f = &ramfs[mc_file_indices[mc_selected]];
        draw_string(VGA_WIDTH/2 + 2, 3, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), "File:");
        draw_string(VGA_WIDTH/2 + 8, 3, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE), f->name);
        draw_string(VGA_WIDTH/2 + 2, 4, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), "Size:");
        // Super basic int to string for size
        char size_str[16];
        int s = f->size;
        int idx = 0;
        if (s == 0) { size_str[idx++] = '0'; }
        while (s > 0) { size_str[idx++] = '0' + (s % 10); s /= 10; }
        size_str[idx] = 'B'; size_str[idx+1] = '\0';
        // reverse
        for(int k=0; k<idx/2; k++) { char t=size_str[k]; size_str[k]=size_str[idx-1-k]; size_str[idx-1-k]=t; }
        draw_string(VGA_WIDTH/2 + 8, 4, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLUE), size_str);
    }
    
    // Footer
    draw_rect(0, VGA_HEIGHT-1, VGA_WIDTH, 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_CYAN), ' ');
    draw_string(0, VGA_HEIGHT-1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_CYAN), " 1Help  2Menu  3View  4Edit  5Copy  6RenMov  7Mkdir  8Delete  9PullDn  10Quit");
}

// ----------------------------------------------------------------------------
// Text Editor (nano Clone)
// ----------------------------------------------------------------------------
char nano_filename[32];
char nano_buffer[FILE_SIZE];
int nano_cursor = 0;

void render_nano() {
    draw_rect(0, 0, VGA_WIDTH, 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), ' ');
    draw_string(2, 0, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), "GNU nano 6.2");
    draw_string(30, 0, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), nano_filename);

    draw_rect(0, 1, VGA_WIDTH, VGA_HEIGHT - 3, vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK), ' ');

    int x = 0, y = 1;
    for (int i = 0; i < nano_cursor; i++) {
        if (nano_buffer[i] == '\n') {
            x = 0; y++;
        } else {
            terminal_buffer[y * VGA_WIDTH + x] = vga_entry(nano_buffer[i], vga_entry_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK));
            x++;
            if (x >= (int)VGA_WIDTH) { x = 0; y++; }
        }
    }
    // Cursor block
    terminal_buffer[y * VGA_WIDTH + x] = vga_entry(' ', vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY));

    draw_rect(0, VGA_HEIGHT - 2, VGA_WIDTH, 2, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), ' ');
    draw_string(1, VGA_HEIGHT - 2, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), "ESC Exit/Save    ^O Write Out    ^W Where Is    ^K Cut Text");
    draw_string(1, VGA_HEIGHT - 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), "^G Get Help      ^C Cur Pos      ^J Justify     ^U Uncut Text");
}

void open_nano(const char* filename) {
    strcpy(nano_filename, filename);
    memset(nano_buffer, 0, FILE_SIZE);
    nano_cursor = 0;
    
    // Load file if exists
    for (int i = 0; i < MAX_FILES; i++) {
        if (ramfs[i].used && strcmp(ramfs[i].name, filename) == 0) {
            memcpy(nano_buffer, ramfs[i].content, ramfs[i].size);
            nano_cursor = ramfs[i].size;
            break;
        }
    }
    current_state = STATE_NANO;
    render_nano();
}

void exit_to_shell() {
    current_state = STATE_SHELL;
    terminal_initialize();
    terminal_writestring("root@arena-os# ");
}

// ----------------------------------------------------------------------------
// GUI
// ----------------------------------------------------------------------------
int cursor_x = 40, cursor_y = 12;
bool browser_open = false;

void render_gui() {
    draw_rect(0, 0, VGA_WIDTH, VGA_HEIGHT, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_CYAN), ' ');
    draw_rect(0, VGA_HEIGHT - 1, VGA_WIDTH, 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), ' ');
    draw_string(2, VGA_HEIGHT - 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), "ArenaOS Desktop");
    draw_string(VGA_WIDTH - 25, VGA_HEIGHT - 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), "Use Arrow Keys & Enter");

    uint8_t icon_color = vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE);
    draw_rect(5, 5, 14, 5, icon_color, ' ');
    draw_string(7, 6, icon_color, "arena.ai");
    draw_string(7, 8, icon_color, " Browser ");

    if (browser_open) {
        int bx = 10, by = 2, bw = 60, bh = 20;
        draw_rect(bx + 1, by + 1, bw, bh, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_DARK_GREY), ' ');
        draw_rect(bx, by, bw, bh, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_WHITE), ' ');
        draw_rect(bx, by, bw, 1, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), ' ');
        draw_string(bx + 2, by, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_BLUE), "Arena.ai - Minimal Web Browser");
        draw_string(bx + bw - 4, by, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_RED), "[X]");
        draw_rect(bx + 1, by + 2, bw - 2, 1, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), ' ');
        draw_string(bx + 2, by + 2, vga_entry_color(VGA_COLOR_DARK_GREY, VGA_COLOR_LIGHT_GREY), " URL: https://arena.ai/ ");
        
        draw_string(bx + 4, by + 5, vga_entry_color(VGA_COLOR_BLUE, VGA_COLOR_WHITE), "   ___                            _ ");
        draw_string(bx + 4, by + 6, vga_entry_color(VGA_COLOR_BLUE, VGA_COLOR_WHITE), "  / _ \\                          (_)");
        draw_string(bx + 4, by + 7, vga_entry_color(VGA_COLOR_BLUE, VGA_COLOR_WHITE), " / /_\\ \\_ __ ___ _ __   __ _      _ ");
        draw_string(bx + 4, by + 8, vga_entry_color(VGA_COLOR_BLUE, VGA_COLOR_WHITE), " |  _  | '__/ _ \\ '_ \\ / _` |    | |");
        draw_string(bx + 4, by + 9, vga_entry_color(VGA_COLOR_BLUE, VGA_COLOR_WHITE), " | | | | | |  __/ | | | (_| | _  | |");
        draw_string(bx + 4, by + 10, vga_entry_color(VGA_COLOR_BLUE, VGA_COLOR_WHITE), " \\_| |_/_|  \\___|_| |_|\\__,_|(_) |_|");
                                                                     
        draw_string(bx + 4, by + 13, vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_WHITE), "Welcome to the future of AI operating systems.");
        draw_string(bx + 4, by + 17, vga_entry_color(VGA_COLOR_DARK_GREY, VGA_COLOR_WHITE), "Press ESC or click [X] to close.");
    }
    
    // Cursor
    if (cursor_x >= 0 && cursor_x < (int)VGA_WIDTH && cursor_y >= 0 && cursor_y < (int)VGA_HEIGHT) {
        terminal_buffer[cursor_y * VGA_WIDTH + cursor_x] = vga_entry('+', vga_entry_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK));
    }
}

// ----------------------------------------------------------------------------
// Shell Commands
// ----------------------------------------------------------------------------
void execute_command(char* cmd) {
    if (cmd[0] == '\0') return;

    char base_cmd[32] = {0};
    char arg[32] = {0};
    char* space = strchr(cmd, ' ');
    if (space) {
        int len = space - cmd;
        memcpy(base_cmd, cmd, len);
        base_cmd[len] = '\0';
        strcpy(arg, space + 1);
    } else {
        strcpy(base_cmd, cmd);
    }

    if (strcmp(base_cmd, "help") == 0) {
        terminal_writestring("Commands: help, clear, about, gui, top, mc, nano <file>, ls, cat <file>, touch <file>, rm <file>\n");
    } else if (strcmp(base_cmd, "clear") == 0) {
        terminal_initialize();
    } else if (strcmp(base_cmd, "about") == 0) {
        terminal_writestring("ArenaOS version 0.3 - Featuring RAMFS & User Tools\n");
    } else if (strcmp(base_cmd, "gui") == 0) {
        current_state = STATE_GUI; render_gui();
    } else if (strcmp(base_cmd, "top") == 0) {
        current_state = STATE_TOP; render_top();
    } else if (strcmp(base_cmd, "mc") == 0) {
        current_state = STATE_MC; render_mc();
    } else if (strcmp(base_cmd, "nano") == 0) {
        if (arg[0] == '\0') terminal_writestring("Usage: nano <filename>\n");
        else open_nano(arg);
    } else if (strcmp(base_cmd, "ls") == 0) {
        int count = 0;
        for (int i = 0; i < MAX_FILES; i++) {
            if (ramfs[i].used) {
                terminal_writestring(ramfs[i].name); terminal_writestring("  "); count++;
            }
        }
        if (count > 0) terminal_writestring("\n");
        else terminal_writestring("(empty)\n");
    } else if (strcmp(base_cmd, "touch") == 0) {
        if (arg[0] == '\0') { terminal_writestring("Usage: touch <filename>\n"); return; }
        for (int i = 0; i < MAX_FILES; i++) {
            if (!ramfs[i].used) {
                ramfs[i].used = true;
                strcpy(ramfs[i].name, arg);
                ramfs[i].size = 0;
                terminal_writestring("Created file.\n");
                return;
            }
        }
        terminal_writestring("Error: RAMFS full.\n");
    } else if (strcmp(base_cmd, "rm") == 0) {
        for (int i = 0; i < MAX_FILES; i++) {
            if (ramfs[i].used && strcmp(ramfs[i].name, arg) == 0) {
                ramfs[i].used = false;
                terminal_writestring("Removed file.\n");
                return;
            }
        }
        terminal_writestring("File not found.\n");
    } else if (strcmp(base_cmd, "cat") == 0) {
        for (int i = 0; i < MAX_FILES; i++) {
            if (ramfs[i].used && strcmp(ramfs[i].name, arg) == 0) {
                terminal_writestring(ramfs[i].content);
                terminal_writestring("\n");
                return;
            }
        }
        terminal_writestring("File not found.\n");
    } else {
        terminal_writestring("Command not found: "); terminal_writestring(base_cmd); terminal_writestring("\n");
    }
}

// ----------------------------------------------------------------------------
// Main Loop & Keyboard Driver
// ----------------------------------------------------------------------------
const char kbd_us[128] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0,  ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

void kernel_main(void) {
	terminal_initialize();
    
    // Initialize RAMFS with a file
    memset(ramfs, 0, sizeof(ramfs));
    ramfs[0].used = true;
    strcpy(ramfs[0].name, "readme.txt");
    strcpy(ramfs[0].content, "Welcome to ArenaOS v0.3!\n\nThis is a fully functional RAMFS.\nTry opening this in nano!\n");
    ramfs[0].size = strlen(ramfs[0].content);

	terminal_writestring("Welcome to ArenaOS v0.3!\n");
    terminal_writestring("New Tools available: top, nano <file>, mc (File Explorer), ls, cat, touch, rm\n\n");
    terminal_writestring("root@arena-os# ");

    char input_buffer[256];
    int buffer_index = 0;

    while (1) {
        if (inb(0x64) & 1) { // Poll Keyboard
            uint8_t scancode = inb(0x60);
            
            if (!(scancode & 0x80)) { // Key press
                char c = kbd_us[scancode];
                
                // STATE: NANO
                if (current_state == STATE_NANO) {
                    if (scancode == 0x01) { // ESC -> Save & Exit
                        bool saved = false;
                        for (int i = 0; i < MAX_FILES; i++) {
                            if (ramfs[i].used && strcmp(ramfs[i].name, nano_filename) == 0) {
                                memcpy(ramfs[i].content, nano_buffer, nano_cursor);
                                ramfs[i].content[nano_cursor] = '\0';
                                ramfs[i].size = nano_cursor;
                                saved = true; break;
                            }
                        }
                        if (!saved) { // Create new
                            for (int i = 0; i < MAX_FILES; i++) {
                                if (!ramfs[i].used) {
                                    ramfs[i].used = true;
                                    strcpy(ramfs[i].name, nano_filename);
                                    memcpy(ramfs[i].content, nano_buffer, nano_cursor);
                                    ramfs[i].content[nano_cursor] = '\0';
                                    ramfs[i].size = nano_cursor;
                                    break;
                                }
                            }
                        }
                        exit_to_shell();
                        buffer_index = 0;
                    } else if (c == '\b') {
                        if (nano_cursor > 0) { nano_cursor--; nano_buffer[nano_cursor] = '\0'; render_nano(); }
                    } else if (c) {
                        if (nano_cursor < FILE_SIZE - 1) { nano_buffer[nano_cursor++] = c; render_nano(); }
                    }
                } 
                // STATE: TOP
                else if (current_state == STATE_TOP) {
                    if (scancode == 0x01 || c == 'q') { exit_to_shell(); buffer_index = 0; }
                } 
                // STATE: MIDNIGHT COMMANDER
                else if (current_state == STATE_MC) {
                    if (scancode == 0x01 || scancode == 0x44) { exit_to_shell(); buffer_index = 0; } // ESC or F10
                    else if (scancode == 0x48 && mc_selected > 0) { mc_selected--; render_mc(); } // UP
                    else if (scancode == 0x50 && mc_selected < mc_total_files - 1) { mc_selected++; render_mc(); } // DOWN
                    else if (scancode == 0x1C && mc_total_files > 0) { // ENTER
                        open_nano(ramfs[mc_file_indices[mc_selected]].name);
                    }
                }
                // STATE: GUI
                else if (current_state == STATE_GUI) {
                    if (scancode == 0x48 && cursor_y > 0) cursor_y--;
                    if (scancode == 0x50 && cursor_y < (int)VGA_HEIGHT - 1) cursor_y++;
                    if (scancode == 0x4B && cursor_x > 0) cursor_x--;
                    if (scancode == 0x4D && cursor_x < (int)VGA_WIDTH - 1) cursor_x++;
                    if (scancode == 0x01) { // ESC
                        if (browser_open) browser_open = false;
                        else { exit_to_shell(); buffer_index = 0; }
                    }
                    if (scancode == 0x1C) { // ENTER
                        if (!browser_open && cursor_x >= 5 && cursor_x <= 19 && cursor_y >= 5 && cursor_y <= 10) {
                            browser_open = true;
                        } else if (browser_open) {
                            if (cursor_x >= 66 && cursor_x <= 70 && cursor_y == 2) browser_open = false; // [X] close
                        }
                    }
                    if (current_state == STATE_GUI) render_gui();
                } 
                // STATE: SHELL
                else {
                    if (c) {
                        if (c == '\n') {
                            terminal_putchar('\n');
                            input_buffer[buffer_index] = '\0';
                            execute_command(input_buffer);
                            buffer_index = 0;
                            if (current_state == STATE_SHELL) terminal_writestring("root@arena-os# ");
                        } else if (c == '\b') {
                            if (buffer_index > 0) { buffer_index--; terminal_putchar('\b'); }
                        } else {
                            if (buffer_index < 255) { input_buffer[buffer_index++] = c; terminal_putchar(c); }
                        }
                    }
                }
            }
        }
    }
}

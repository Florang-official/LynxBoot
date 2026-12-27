#include "boot.h"
namespace {

class Shell {
    static const int LEN = 128, HIST = 16;
    char cwd[LEN] = "/";
    char hist[HIST][LEN] = {};
    int count = 0, status = 0;

    void prompt() { print("boot:"); print(cwd); print("$ "); }
    static bool starts(const char *s, const char *p) { while (*p) if (*s++ != *p++) return false; return true; }

    // build an absolute path, resolving . and ..
    static bool is_disk(const char *s) { return s[0] == 'h' && s[1] == 'd' && s[2] >= '0' && s[2] <= '3' && s[3] == ':'; }
    void resolve(const char *in, char *out) {
        if (is_disk(in)) {
            char r[6] = { 'h', 'd', in[2], ':', '/', 0 };
            str_copy(out, r, LEN);
            in += 4;
        } else str_copy(out, *in == '/' ? "/" : cwd, LEN);
        int root = is_disk(out) ? 5 : 1;
        while (*in) {
            if (*in == '/') { in++; continue; }
            char part[64]; int n = 0;
            while (*in && *in != '/') { if (n < 63) part[n++] = *in; in++; }
            part[n] = 0;
            int l = str_len(out);
            if (str_eq(part, ".")) continue;
            if (str_eq(part, "..")) {
                while (l > root && out[l - 1] != '/') l--;
                out[l > root ? l - 1 : root] = 0;
                continue;
            }
            if (l > root && l < LEN - 1) out[l++] = '/';
            str_copy(out + l, part, LEN - l);
        }
    }
    static int ls_cb(const char *n, const File *f, void *) {
        print(n);
        if (f->dir) print("/"); else { print("  "); print_num(f->size); }
        print("\n");
        return 0;
    }
    struct Comp { const char *pre; char found[64]; int hits; bool dir; };
    static int comp_cb(const char *n, const File *f, void *c) {
        Comp *x = static_cast<Comp *>(c);
        if (starts(n, x->pre)) { str_copy(x->found, n, 64); x->dir = f->dir; x->hits++; }
        return 0;
    }
    void complete(char *line, int &len) {
        int s = len;
        while (s && line[s - 1] != ' ') s--;
        int b = len;
        while (b > s && line[b - 1] != '/') b--;
        char dir[LEN], abs[LEN];
        str_copy(dir, line + s, b - s + 1);
        resolve(dir, abs);
        File d;
        Comp c = { line + b, {0}, 0, false };
        if (fs_find(abs, &d) || !d.dir) return;
        fs_list(&d, comp_cb, &c);
        if (c.hits != 1) { print("\n"); fs_list(&d, ls_cb, nullptr); prompt(); print(line); return; }
        for (const char *p = c.found + (len - b); *p && len < LEN - 2; p++) { line[len++] = *p; con_putc(*p); }
        char t = c.dir ? '/' : ' ';
        line[len++] = t; line[len] = 0; con_putc(t);
    }
    void erase(int &len, char *line) { while (len) { len--; print("\b \b"); } line[0] = 0; }

    void readline(char *line) {
        int len = 0, at = count;
        line[0] = 0;
        for (;;) {
            int k = key_get(), c = k & 0xFF, sc = k >> 8;
            if (c == '\r') { print("\n"); break; }
            if (c == 3) { print("^C\n"); line[0] = 0; return; }
            if (c == 12) { con_clear(); prompt(); print(line); }
            else if (c == '\b') { if (len) { line[--len] = 0; print("\b \b"); } }
            else if (c == '\t') complete(line, len);
            else if (sc == 0x48 || sc == 0x50) {
                int first = count > HIST ? count - HIST : 0;
                if (sc == 0x48 && at > first) at--;
                else if (sc == 0x50 && at < count) at++;
                else continue;
                erase(len, line);
                if (at < count) { str_copy(line, hist[at % HIST], LEN); len = str_len(line); print(line); }
            } else if (c >= 32 && c < 127 && len < LEN - 1) { line[len++] = c; line[len] = 0; con_putc(c); }
        }
        if (len) str_copy(hist[count++ % HIST], line, LEN);
    }

    int run(char *cmd) {
        while (*cmd == ' ') cmd++;
        char *arg = cmd;
        while (*arg && *arg != ' ') arg++;
        if (*arg) *arg++ = 0;
        while (*arg == ' ') arg++;
        for (int l = str_len(arg); l && arg[l - 1] == ' '; ) arg[--l] = 0;
        if (!*cmd) return 0;
        char path[LEN]; File f;
        if (str_eq(cmd, "help")) print("help ls cd pwd cat echo history clear reboot halt\n"
                                       "cesta args]  entries  reload  set klic hodnota|boot [number|path args]  entries  reload  set key value|cesta args]  entries  reload  set klic hodnota\n"
                                       "a ; b   a && b   $?   Tab, sipky, Ctrl+C, Ctrl+L\n");
        else if (str_eq(cmd, "echo")) { if (str_eq(arg, "$?")) print_num(status); else print(arg); print("\n"); }
        else if (str_eq(cmd, "pwd")) { print(cwd); print("\n"); }
        else if (str_eq(cmd, "clear")) con_clear();
        else if (str_eq(cmd, "reboot")) hw_reboot();
        else if (str_eq(cmd, "halt")) hw_halt();
        else if (str_eq(cmd, "history")) {
            for (int i = count > HIST ? count - HIST : 0; i < count; i++) { print(hist[i % HIST]); print("\n"); }
        } else if (str_eq(cmd, "ls") || str_eq(cmd, "cd") || str_eq(cmd, "cat")) {
            resolve(*arg ? arg : (cmd[1] == 'd' ? "/" : "."), path);
            if (fs_find(path, &f)) { print("not found: "); print(path); print("\n"); return 1; }
            if (cmd[1] == 'a') {
                if (f.dir) { print("is a directory\n"); return 1; }
                char b[65];
                for (uint32_t o = 0; o < f.size; o += 64) {
                    uint32_t n = f.size - o < 64 ? f.size - o : 64;
                    if (fs_read(&f, o, b, n)) { print("read error\n"); return 1; }
                    for (uint32_t i = 0; i < n; i++) con_putc(b[i] == '\n' || (b[i] >= 32 && b[i] < 127) ? b[i] : '.');
                }
            } else if (!f.dir) { print("not a directory\n"); return 1; }
            else if (cmd[1] == 'd') str_copy(cwd, path, LEN);
            else fs_list(&f, ls_cb, nullptr);
        } else if (str_eq(cmd, "boot")) {
            char *extra = arg;
            while (*extra && *extra != ' ') extra++;
            if (*extra) *extra++ = 0;
            const char *err;
            if (arg[0] >= '1' && arg[0] <= '8' && !arg[1]) err = cfg_boot(arg[0] - '0');
            else {
                resolve(*arg ? arg : "/boot/kernel.elf", path);
                static Entry e;
                cfg_manual(&e, path, extra);
                err = boot_kernel(&e);
            }
            print("boot: "); print(err); print("\n");
            return 1;
        } else if (str_eq(cmd, "entries")) cfg_entries();
        else if (str_eq(cmd, "reload")) {
            const char *err = cfg_load();
            if (err) { print(err); print("\n"); return 1; }
        } else if (str_eq(cmd, "set")) {
            char *v = arg;
            while (*v && *v != ' ') v++;
            if (*v) *v++ = 0;
            if (cfg_set(arg, v)) { print("set bits|graphics|resolution|color|timeout VALUE\n"); return 1; }
        } else { print(cmd); print(": command not found\n"); return 127; }
        return 0;
    }

public:
    [[noreturn]] void loop() {
        char line[LEN];
        for (;;) {
            prompt();
            readline(line);
            char *p = line;
            bool need_ok = false;
            while (*p) {
                char *start = p, *end = p;
                while (*end && *end != ';' && !(end[0] == '&' && end[1] == '&')) end++;
                bool is_and = *end == '&';
                p = *end ? end + (is_and ? 2 : 1) : end;
                *end = 0;
                if (!need_ok || status == 0) status = run(start);
                need_ok = is_and;
            }
        }
    }
};
Shell shell;
}

extern "C" void shell_run(const char *reason) {
    print("\n[!] "); print(reason); print("\nRescue shell, type help.\n");
    fs_init();
    shell.loop();
}

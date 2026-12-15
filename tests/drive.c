// Scripted pointer/keyboard for the nested test session. Reads commands from stdin:
//   move X Y | glide X Y MS | down B | up B | key CODE | keydown CODE | keyup CODE | sleep MS | run SHELL COMMAND
#include "fake-input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wayland-client.h>
static struct org_kde_kwin_fake_input *in;
static void add(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v)
{ (void)d; if (!strcmp(i, "org_kde_kwin_fake_input")) in = wl_registry_bind(r, n, &org_kde_kwin_fake_input_interface, v < 4 ? v : 4); }
static void del(void *d, struct wl_registry *r, uint32_t n) { (void)d; (void)r; (void)n; }
static const struct wl_registry_listener l = {add, del};
static unsigned btn(int b) { return b == 3 ? 0x111 : b == 2 ? 0x112 : 0x110; }
int main(void)
{
    struct wl_display *d = wl_display_connect(NULL);
    if (!d) return fprintf(stderr, "no display\n"), 1;
    wl_registry_add_listener(wl_display_get_registry(d), &l, NULL);
    wl_display_roundtrip(d);
    if (!in) return fprintf(stderr, "no fake input\n"), 1;
    org_kde_kwin_fake_input_authenticate(in, "drive", "test");
    double x = 0, y = 0; char line[1024];
    setvbuf(stdin, NULL, _IONBF, 0);
    while (fgets(line, sizeof line, stdin)) {
        double a, b; int n;
        if (sscanf(line, "move %lf %lf", &a, &b) == 2) {
            x = a; y = b;
            org_kde_kwin_fake_input_pointer_motion_absolute(in, wl_fixed_from_double(x), wl_fixed_from_double(y));
        } else if (sscanf(line, "glide %lf %lf %d", &a, &b, &n) == 3) {
            int steps = n / 2 ? n / 2 : 1; double x0 = x, y0 = y;
            for (int i = 1; i <= steps; i++) {
                x = x0 + (a - x0) * i / steps; y = y0 + (b - y0) * i / steps;
                org_kde_kwin_fake_input_pointer_motion_absolute(in, wl_fixed_from_double(x), wl_fixed_from_double(y));
                wl_display_flush(d); usleep(2000);
            }
        } else if (sscanf(line, "down %d", &n) == 1) org_kde_kwin_fake_input_button(in, btn(n), 1);
        else if (sscanf(line, "up %d", &n) == 1) org_kde_kwin_fake_input_button(in, btn(n), 0);
        else if (sscanf(line, "keydown %d", &n) == 1) org_kde_kwin_fake_input_keyboard_key(in, n, 1);
        else if (sscanf(line, "keyup %d", &n) == 1) org_kde_kwin_fake_input_keyboard_key(in, n, 0);
        else if (sscanf(line, "key %d", &n) == 1) { org_kde_kwin_fake_input_keyboard_key(in, n, 1); org_kde_kwin_fake_input_keyboard_key(in, n, 0); }
        else if (sscanf(line, "sleep %d", &n) == 1) { wl_display_roundtrip(d); usleep(n * 1000); }
        else if (!strncmp(line, "run ", 4)) { wl_display_roundtrip(d); if (system(line + 4)) {} }
        wl_display_roundtrip(d);
    }
    return 0;
}

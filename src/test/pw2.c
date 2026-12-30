/* Host regression test for the Paperwhite 2 758x1024 panel: the 1072x1448
 * virtual canvas is scaled into the panel, touches map back to virtual
 * coordinates, updates are 8-pixel aligned, and rotation composes with
 * scaling. RAM buffers and a mocked ioctl. Usage: pw2 */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>

static int fixture_ioctl(int, unsigned long, ...);
#define ioctl fixture_ioctl
#include "../ui/eink.h"
#undef ioctl

static struct mxcfb_rect region;

static int fixture_ioctl(int fd, unsigned long request, ...) {
    (void)fd;
    va_list args;
    va_start(args, request);
    void *arg = va_arg(args, void *);
    va_end(args);
    if (request == MXCFB_SEND_UPDATE) {
        region = ((struct mxcfb_update_data *)arg)->region;
    } else if (request == MXCFB_SEND_UPDATE_PW4) {
        region = ((struct mxcfb_update_data_pw4 *)arg)->region;
    }
    return 0;
}

static unsigned checks;
static void check(int ok, const char *what) {
    ++checks;
    if (!ok) { fprintf(stderr, "FAIL: %s\n", what); exit(1); }
}

enum { VW = 1072, VH = 1448, PW = 758, PH = 1024, PP = 768 };
static unsigned char *canvas, *panel;

static int sent(unsigned left, unsigned top, unsigned width, unsigned height) {
    return region.left == left && region.top == top && region.width == width && region.height == height;
}

static event touched(int x, int y) {
    evq_head = evq_tail = 0;
    evq_push((event){EV_TAP, x, y, x, y});
    return evq[evq_head];
}

int main(void) {
    board_is_pw4 = 0;
    board_set_panel_geometry(PW, PH);
    check(board_pw2() && !strcmp(board_name(), "Kindle Paperwhite 2"), "geometry identifies the PW2");

    base_w = VW; base_h = VH; base_pitch = VW;
    phys_w = PW; phys_h = PH; panel_pitch = PP;
    canvas = calloc((size_t)VW * VH, 1);
    panel = calloc((size_t)PP * PH, 1);
    if (!canvas || !panel) return 2;
    memset(canvas, WHITE, (size_t)VW * VH);
    memset(panel, 0x11, (size_t)PP * PH);
    base_fb = canvas; panel_fb = panel;
    W = VW; H = VH; PITCH = VW; fb = canvas;

    refresh(0, 0, VW, VH, WF_GC16, 1, 0);
    check(sent(0, 0, PW, PH), "the virtual page maps to the full physical panel");
    check(panel[0] == WHITE && panel[PW - 1] == WHITE &&
          panel[(PH - 1) * PP] == WHITE && panel[(PH - 1) * PP + PW - 1] == WHITE,
          "white fills the visible panel corners");

    /* A black block near the middle lands at the scaled position. */
    for (int y = 680; y < 768; y++)
        for (int x = 500; x < 572; x++)
            canvas[y * PITCH + x] = BLACK;
    refresh(500, 680, 72, 88, WF_GC16, 0, 0);
    check(sent(352, 480, 56, 64), "a partial virtual block maps and aligns on the panel");
    check(panel[512 * PP + 379] == BLACK, "the block reaches its scaled panel pixel");
    check(panel[480 * PP + 352] == WHITE, "the rest of the update stays white");

    /* Single-pixel updates still cover the aligned panel column. */
    memset(canvas, WHITE, (size_t)VW * VH);
    refresh(500, 680, 1, 1, WF_A2, 0, 0);
    check(sent(352, 480, 8, 2), "a single virtual pixel maps to an 8-pixel-aligned update");

    event e = touched(379, 512);
    check(e.x == 536 && e.y == 724, "a physical touch maps to the virtual canvas pixel");
    e = touched(0, 0);
    check(e.x == 0 && e.y == 0, "the physical top-left maps to virtual top-left");
    e = touched(PW - 1, PH - 1);
    check(e.x == VW - 1 && e.y == VH - 1, "the physical bottom-right maps to virtual bottom-right");

    /* Rotation uses the virtual landscape canvas, then scales to the panel. */
    screen_turn(TURNED_RIGHT);
    check(W == VH && H == VW && PITCH == VH && fb != canvas, "turned canvas is the virtual landscape page");
    e = touched(0, PH - 1);
    check(e.x == 0 && e.y == 0, "the physical bottom-left is the turned page top-left");
    refresh(0, 0, W, H, WF_GC16, 0, 0);
    check(sent(0, 0, PW, PH), "a turned full page maps to the full panel");
    screen_turn(UPRIGHT);
    check(fb == canvas && W == VW && H == VH && PITCH == VW, "upright draws on the virtual page again");
    e = touched(379, 512);
    check(e.x == 536 && e.y == 724, "upright touches map again");

    free(turned_fb);
    free(panel);
    free(canvas);
    printf("PASS PW2 panel scaling: %u checks; no physical device validation\n", checks);
    return 0;
}

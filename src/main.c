/*
 * FM-1 VIZ Firmware Entry Point
 * - On JieLi AC7911B (FM1_TARGET_WL82): runs 60Hz visual + control loop in wl82 app task.
 * - On Host Linux (FM1_TARGET_HOST): runs a live local HTTP+WebSocket FM-1 B emulator
 *   serving the self-hosted gzipped BBS app on http://127.0.0.1:<port>/ (default 8080).
 */

#include "app/fm1_viz_app.h"
#include "hal/hal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef FM1_TARGET_WL82
int fm1_viz_main(void) {
    static fm1_viz_app_t s_app;
    if (!fm1_viz_app_init(&s_app, FM1_VIZ_HTTP_PORT, true)) {
        hal_log("MAIN", "Failed to initialize FM-1 VIZ firmware");
        return -1;
    }
    while (1) {
        uint32_t t0 = hal_millis();
        fm1_viz_app_step(&s_app, t0);
        uint32_t dt = hal_millis() - t0;
        if (dt < VIZ_FRAME_PERIOD_MS) {
            hal_sleep_ms(VIZ_FRAME_PERIOD_MS - dt);
        }
    }
    return 0;
}
#else
#include <signal.h>
static volatile sig_atomic_t g_keep_running = 1;
static void on_sigint(int s) { (void)s; g_keep_running = 0; }

int main(int argc, char **argv) {
    uint16_t port = 8080;
    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--port") == 0) {
            port = (uint16_t)atoi(argv[i + 1]);
        }
    }

    signal(SIGINT, on_sigint);
    static fm1_viz_app_t s_app;
    if (!fm1_viz_app_init(&s_app, port, true)) {
        fprintf(stderr, "Failed to start FM-1 VIZ host emulator on port %u\n", port);
        return 1;
    }
    printf("FM-1 VIZ Host Emulator running (mode=%d) — open http://127.0.0.1:%u/ in a browser (Ctrl-C to quit)\n",
           (int)s_app.mode, s_app.net_srv.port);

    while (g_keep_running) {
        uint32_t t0 = hal_millis();
        fm1_viz_app_step(&s_app, t0);
        uint32_t dt = hal_millis() - t0;
        if (dt < VIZ_FRAME_PERIOD_MS) {
            hal_sleep_ms(VIZ_FRAME_PERIOD_MS - dt);
        }
    }
    fm1_viz_app_shutdown(&s_app);
    return 0;
}
#endif

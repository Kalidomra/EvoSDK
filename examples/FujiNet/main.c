#include "evo.h"
#include "evo_fujinet.h"

/* A small public GET. Only count bytes, never interpret untrusted content. */
static unsigned total;
static bool reading;
static uint32_t started;
static uint8_t data[512];

static void finish(const char *message)
{
    evo_fn_close(evo, 0);
    reading = false;
    evo_text(2, 12, "                            ");
    evo_text(2, 12, message);
}

void game_start(void)
{
    evo_text(2, 3, "FUJINET / HTTPS");
    evo_text(2, 6, "EXAMPLE.COM");
    evo_text(2, 9, "BODY BYTES");
    evo_text(2, 12, evo_fn_available(evo) ? "READY" : "API UNAVAILABLE");
    evo_text(2, 19, "FIRE FETCHES / ARM EXITS");
}

bool game_frame(void)
{
    if (evo_quit()) {
        if (reading) evo_fn_close(evo, 0);
        return false;
    }
    if (!evo_fn_available(evo)) return true;
    if (!reading) {
        if (!evo_pressed(JOY_FIRE)) return true;
        total = 0;
        evo_number(15, 9, total, 6);
        evo_text(2, 12, "CONNECTING                  ");
        started = evo->get_tick();
        reading = evo_fn_open(evo, 0, "https://example.com/", 4, 0);
        if (!reading) finish("OPEN FAILED");
        return true;
    }
    EvoFnStatus s;
    if (evo->get_tick() - started > 45000u) finish("TIMEOUT");
    else if (!evo_fn_status(evo, 0, &s)) finish("STATUS FAILED");
    else if (s.waiting) {
        unsigned n = s.waiting < sizeof data ? s.waiting : sizeof data;
        int got = evo_fn_read(evo, 0, data, n);
        if (got < 0) finish("READ FAILED");
        else {
            total += (unsigned)got;
            evo_number(15, 9, total, 6);
        }
    } else if (!s.connected) {
        finish(s.error == EVO_FN_EOF && total ? "DONE" : "NO RESPONSE");
    }
    return true;
}

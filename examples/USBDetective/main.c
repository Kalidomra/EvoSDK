#include "evo.h"

/* Use one set of labels for the 32-column TV and the longer SD report. */
enum { HISTORY = 128, ROWS = 12 };
static EvoUsbDiagnostics_t snapshot;
#define bus (snapshot.bus)
static EvoUsbEvent_t history[HISTORY];
static unsigned seen, recorded, lost, view, port, offset, next_file;
static uint32_t start_ms, saved_seq, last_poll;
static bool available, attempted, saved;
static char filename[13], report[16384], line[160];
static unsigned length, pos;
static bool overflow;

/* Controller-only labels still work if the entire USB branch is dead. */
static const char *const fields[] = {
    "TEST", "ADAPTER", "HUB", "HUB POWER", "SUPPLY", "CABLE", "USB-C PLUG",
    "LOAD", "ORDER", "METER LOCATION", "METER READING"
};
static const char *const choices[][12] = {
    {"UNSET","BASELINE","COMPARE","RECONNECT","SWAP PORT","SWAP POWER","FLIP PLUG","ADD LOAD"},
    {"UNSET","NONE","Y A","Y B","Y C","OTG A","OTG B","OTG C","DOCK A","DOCK B","OTHER"},
    {"UNSET","NONE","BUILT IN","HUB A","HUB B","HUB C","HUB D","CHAINED"},
    {"UNSET","BUS","EXTERNAL","UNKNOWN"},
    {"UNSET","NONE","A","B","C","D"},
    {"UNSET","FIXED","A","B","C","D"},
    {"UNSET","SIDE A","SIDE B"},
    {"UNSET","EMPTY","KEYBOARD","MOUSE","KEY + MOUSE","GAMEPAD","TWO PADS","MIXED","OTHER"},
    {"UNSET","COLD BOOT","USB FIRST","EVO FIRST","HOT PLUG","REPLUG"},
    {"UNSET","NONE","SUPPLY","EVO INPUT","DATA LEG","HUB INPUT","HUB OUTPUT"},
    {"UNSET","DARK","0V","ABOUT 5V","DROPS","FLICKERS","OTHER"}
};
enum { FIELD_COUNT = sizeof fields / sizeof *fields };
static unsigned field, selected[FIELD_COUNT], inputs_saved;
static bool edited;

static unsigned inputs(void)
{
    unsigned total = 0;
    for (unsigned i=0;i<=bus.ports;++i)
        if (!(bus.device[i].kinds & EVO_USB_HUB)) total += bus.device[i].packets;
    return total;
}

static const char *power_mode(unsigned flags) {
    return (flags&2) ? "FIXED" : (flags&1) ? "PER PORT" : "GROUP";
}
static const char *oc_mode(unsigned flags) {
    return (flags&16) ? "NONE" : (flags&8) ? "PER PORT" : "GLOBAL";
}

static const char *stage(unsigned n)
{
    static const char *const names[] = {
        "IDLE","DEBOUNCE","RESET","RECOVER","DEVICE","ADDRESS","SETTLE",
        "CONFIG SIZE","CONFIG","IDENTITY","CONFIGURE","HID REPORT","BOOT",
        "RUNNING","UNSUPPORTED","LOCK LED","HUB DESC","HUB POWER","POWER GOOD",
        "REPOWER","HUB STATUS","HUB ACK","PORT STATUS","PORT ACK","PORT DELAY",
        "PORT RESET","RESET POLL","PORT RECOVER","PORT DISABLE","ID PROBE"
    };
    return n < sizeof names / sizeof *names ? names[n] : "UNKNOWN";
}

static const char *state(const EvoUsbDevice_t *d)
{
    static const char *const names[] = {"EMPTY","STARTING","READY","UNSUPPORTED","FAILED"};
    return d->state <= EVO_USB_FAILED ? names[d->state] : "UNKNOWN";
}

static const char *speed(unsigned n)
{
    return n == 1 ? "LOW 1.5M" : n == 2 ? "FULL 12M" : n == 3 ? "HIGH 480M" : "--";
}

static const char *yes(unsigned n) { return n ? "YES" : "NO"; }
static void put(char c) {
    if (pos + 1 < sizeof line) line[pos++] = c;
    else overflow = true;
}
static void add(const char *s) { while (*s) put(*s++); }
static void num(unsigned v, unsigned base, unsigned width)
{
    char temp[10];
    unsigned i = 0;
    do { temp[i++] = "0123456789ABCDEF"[v % base]; v /= base; } while (v);
    while (width > i) { put('0'); --width; }
    while (i) put(temp[--i]);
}
static void dec(unsigned n) { num(n,10,1); }
static void hex(unsigned n) { num(n,16,4); }
static void node(unsigned i) {
    if (!i) add("ROOT");
    else { put('P'); dec(i); }
}
static void kinds(unsigned k)
{
    if (k & EVO_USB_HUB) add("HUB ");
    if (k & EVO_USB_KEYBOARD) add("KEYBOARD ");
    if (k & EVO_USB_MOUSE) add("MOUSE ");
    if (k & EVO_USB_PAD) add("PAD ");
    if (!k) add("--");
}
static void id(unsigned a,unsigned b) { hex(a); put(':'); hex(b); }

static void tv(int y)
{
    line[pos] = 0;
    evo_text(1,y,line);
    pos = 0;
}
static void row(int y, const char *s) { add(s); tv(y); }
static void log_line(void)
{
    if (length + pos + 2 <= sizeof report) {
        for (unsigned i=0; i<pos; ++i) report[length++] = line[i];
        report[length++] = '\r'; report[length++] = '\n';
    } else overflow = true;
    pos = 0;
}

static void event(const EvoUsbEvent_t *e, bool full)
{
    if (full) { dec(e->ms); add(" ms "); }
    else { num((e->ms/1000)%10000,10,4); put('.'); dec((e->ms/100)%10); put(' '); }
    node(e->port); put(' ');
    switch (e->event) {
    case EVO_USB_VBUS: add(e->a ? "5V PRESENT" : "5V ABSENT"); break;
    case EVO_USB_ATTACH: add("ATTACH"); break;
    case EVO_USB_DETACH: add("DETACH"); if (full && (e->a || e->b)) { put(' '); id(e->a,e->b); } break;
    case EVO_USB_RESET: add("RESET"); break;
    case EVO_USB_ONLINE: kinds(e->a); if (e->b) { dec(e->b); add(" PORTS"); } break;
    case EVO_USB_UNHANDLED: add("UNSUPPORTED"); break;
    case EVO_USB_ERROR: {
        static const char *const why[] = {"?","RESET","BAD DESC","STALL","TIMEOUT","IO","PIPE","LINK LOST"};
        add("ERR "); add(e->a < 8 ? why[e->a] : "?");
        if (full) { add(" bytes="); dec(e->b); }
        break;
    }
    case EVO_USB_HUB_STATUS:
    case EVO_USB_PORT:
        if (e->a & (e->port ? 8u : 2u)) add("OVERCURRENT ");
        else if (e->port) add(e->a & 256 ? "POWER ON " : "POWER OFF ");
        else add("HUB STATUS ");
        hex(e->a);
        if (full) { add(" change="); hex(e->b); }
        break;
    case EVO_USB_ID: id(e->a,e->b); break;
    case EVO_USB_PROBE_ERROR:
        add("NO "); add(e->a==0 ? "DEVICE ID" : e->a==1 ? "LANGUAGE" : e->a==2 ? "MAKER" :
                       e->a==3 ? "MODEL" : "HUB STATUS");
        break;
    case EVO_USB_RETRY: add("RETRY"); break;
    default: add("UNKNOWN"); break;
    }
    if (full) { add("  ["); add(stage(e->stage)); put(']'); }
}

static void sample(void)
{
    available = evo_usb_diagnostics(evo,&snapshot);
    if (!available) return;
    unsigned pending = bus.sequence - seen;
    if (pending > EVO_USB_EVENTS) {
        lost += pending - EVO_USB_EVENTS;
        seen = bus.sequence - EVO_USB_EVENTS;
    }
    while (seen != bus.sequence) {
        if (recorded >= HISTORY) ++lost;
        history[recorded++ % HISTORY] = snapshot.events[seen++ % EVO_USB_EVENTS];
    }
    if (port > bus.ports) port = 0;
}
static unsigned count(void) { return recorded < HISTORY ? recorded : HISTORY; }

static void make_report(void)
{
    length = pos = 0; overflow = false;
    add("USB DETECTIVE   /   EvoSD "); add(evo->firmware_version ? evo->firmware_version : ""); log_line();
    add("SETUP / labels and meter observations entered by the tester"); log_line();
    for (unsigned i=0;i<FIELD_COUNT;++i) {
        add(fields[i]); add("  "); add(choices[i][selected[i]]); log_line();
    }
    log_line(); add("OBSERVED BY EVOSD"); log_line();
    add("USB host uptime (ms) "); dec(bus.ms); add("   Host active "); add(yes(bus.active));
    add("   Stage "); add(stage(bus.stage)); log_line();
    add("Evo USB 5V present "); add(yes(bus.vbus)); add("   Root link "); add(yes(bus.connected));
    add("   Hub ports "); dec(bus.ports); log_line();
    add("Reset attempts "); dec(bus.resets); add("   Host errors "); dec(bus.errors); log_line();
    add("Root link losses "); dec(bus.disconnects); add("   Evo 5V losses "); dec(bus.vbus_losses); log_line();
    add("5V is sensed at Evo, not at the keyboard. Port power is a hub status bit."); log_line();
    add("IDs belong to USB devices. A power-only adapter or PD controller may be invisible."); log_line();
    if (bus.advertised_ports) {
        add("Hub advertised ports "); dec(bus.advertised_ports);
        add("   Scanned ports "); dec(bus.ports); add("   Hub flags "); hex(bus.hub_flags); log_line();
        add("Power switching "); add(power_mode(bus.hub_flags)); add("   Overcurrent protection ");
        add(oc_mode(bus.hub_flags)); add("   Power good delay (ms) "); dec(2*bus.power_good_units); log_line();
        add("Controller current (mA) "); dec(bus.hub_current_ma); add("   Fixed port bitmap ");
        hex(bus.nonremovable); log_line();
        if (!bus.ports) { add("Unsupported hub descriptor or port count. Limit is seven ports, one tier."); log_line(); }
    }
    for (unsigned i=0; i<=bus.ports; ++i) {
        const EvoUsbDevice_t *d = bus.device+i;
        log_line();
        node(i); add("   "); add(state(d)); add("   "); kinds(d->kinds);
        add("   Speed "); add(speed(d->speed)); add("   EP0 "); dec(d->mps); log_line();
        add("VID:PID ");
        if (d->valid_id) {
            id(d->vendor,d->product); add("   bcdDevice "); hex(d->revision);
            add("   Device class "); num(d->device_class,16,2);
        } else add("unavailable");
        add("   Probe "); add(d->probe==1?"pending":d->probe==2?"complete":d->probe==3?"partial":"--"); log_line();
        add("Manufacturer  "); add(d->manufacturer[0]?d->manufacturer:"--"); log_line();
        add("Product       "); add(d->model[0]?d->model:"--"); log_line();
        if (d->valid_id) {
            add("bcdUSB "); hex(d->usb_version); add("   Subclass "); num(d->subclass,16,2);
            add("   Protocol "); num(d->protocol,16,2); log_line();
        }
        if (d->attributes) {
            add("Config attributes "); num(d->attributes,16,2);
            add(d->attributes&64 ? " self-powered" : " bus-powered");
            add("   Declared max bus draw (mA) "); dec(2*d->power_units); log_line();
        }
        add("Interfaces "); dec(d->interfaces); add("   Active interrupt pipes "); dec(d->pipes);
        add("   IN packets "); dec(d->packets); log_line();
        if (i && (d->kinds & EVO_USB_HUB)) { add("Nested hub, downstream ports not scanned."); log_line(); }
        if (i && d->status_valid) {
            add("Port status "); hex(d->status); add("   Power "); add(yes(d->status & 256));
            add("   Connected "); add(yes(d->status & 1)); add("   Enabled "); add(yes(d->status & 2));
            add("   Overcurrent "); add(yes(d->status & 8)); log_line();
            add("Suspended "); add(yes(d->status & 4)); add("   Reset active "); add(yes(d->status & 16)); log_line();
        } else if (!i && (d->kinds & EVO_USB_HUB)) {
            add("Hub status ");
            if (bus.hub_valid) {
                hex(bus.hub_status); add("   Local power lost "); add(yes(bus.hub_status & 1));
                add("   Overcurrent "); add(yes(bus.hub_status & 2));
            } else add("not reported");
            log_line();
        }
    }
    log_line(); add("EVENTS / oldest first   Stored "); dec(count()); add("   Earlier events lost "); dec(lost); log_line();
    for (unsigned i = recorded-count(); i<recorded; ++i) {
        event(&history[i%HISTORY],true); log_line();
    }
}

/* FA_CREATE_NEW preserves earlier reports. Test for an existing name after
 * an open failure so missing or read-only media never causes a long scan. */
static void save(void)
{
    attempted = true;
    saved = false;
    make_report();
    if (overflow) return;
    for (unsigned attempt=0; attempt<64 && next_file<9999; ++attempt) {
        add("USB"); num(++next_file,10,4); add(".TXT");
        for (unsigned k=0;k<pos;++k) filename[k]=line[k];
        filename[pos]=0; pos=0;
        void *f = evo->file_open(filename,0x06);
        if (f) {
            unsigned n = evo->file_write(f,report,length);
            bool closed = evo->file_close(f);
            saved = n == length && closed;
            if (saved) {
                saved_seq = bus.sequence;
                edited = false;
                inputs_saved = inputs();
            }
            return;
        }
        f = evo->file_open(filename,1);
        if (!f || !evo->file_close(f)) return;
    }
}

static void summary(void)
{
    add("EVO 5V "); add(bus.vbus ? "PRESENT" : "ABSENT");
    add("   USB LINK "); add(yes(bus.connected)); tv(3);
    add("HOST "); add(bus.active ? stage(bus.stage) : "NOT STARTED"); tv(4);
    add("RESETS "); dec(bus.resets); add("   ERRORS "); dec(bus.errors); tv(5);
    add("5V DROPS "); dec(bus.vbus_losses); add("   LINK LOST "); dec(bus.disconnects); tv(6);
    row(8,"NODE  VID:PID    DEVICE");
    for (unsigned i=0; i<=bus.ports; ++i) {
        const EvoUsbDevice_t *d = bus.device+i;
        node(i); while (pos<6) put(' ');
        if (d->valid_id) id(d->vendor,d->product);
        else add("----:----");
        add("  ");
        if (i && (d->status & 8)) add("OVERCURRENT");
        else if (i && d->status_valid && !(d->status & 256)) add("POWER OFF");
        else if (d->state != EVO_USB_READY) add(state(d));
        else if ((d->kinds & 7) && (d->kinds & (d->kinds-1))) add("COMPOSITE");
        else kinds(d->kinds);
        tv(9+i);
    }
    if (!bus.ports) {
        if (bus.advertised_ports) row(12,"HUB NOT SCANNED - SEE PAGE 4");
        else if (!bus.active) row(12,"USB HOST INIT FAILED");
        else if (!bus.vbus) row(12,"NO 5V AT EVO USB INPUT");
        else if (!bus.connected) row(12,"5V AT EVO / NO USB DEVICE");
        else row(12,"ROOT ID IS THE USB DEVICE");
        row(14,"SPLITTER MAY HAVE NO USB ID");
        row(15,"LABEL THIS TEST ON PAGE 5");
    }
    if (recorded) event(&history[(recorded-1)%HISTORY],false);
    tv(18);
}

static void details(void)
{
    const EvoUsbDevice_t *d = bus.device+port;
    node(port); add("  "); add(state(d)); add("  "); add(speed(d->speed)); tv(3);
    kinds(d->kinds); tv(4);
    if (d->valid_id) {
        add("VID "); hex(d->vendor); add("  PID "); hex(d->product); add("  REV "); hex(d->revision); tv(5);
        add("CLASS "); num(d->device_class,16,2); add("   EP0 "); dec(d->mps); tv(6);
    } else row(5,"VID / PID UNAVAILABLE");
    add("IN PKTS "); dec(d->packets); add("  PIPES "); dec(d->pipes); tv(7);
    row(8,"MANUFACTURER");
    row(9,d->manufacturer[0]?d->manufacturer:"--");
    row(11,"PRODUCT");
    evo_text(d->model[30] ? 0 : 1,12,d->model[0]?d->model:"--");
    if (d->probe==1) row(13,"READING USB DESCRIPTORS...");
    if (d->probe==3) row(13,"SOME DESCRIPTORS UNAVAILABLE");
    if (d->attributes) {
        add(d->attributes&64?"SELF":"BUS"); add("  MAX "); dec(2*d->power_units);
        add("mA  IF "); dec(d->interfaces); tv(14);
    }
    if (port && d->status_valid) {
        add("PORT "); hex(d->status); add("   POWER "); add(yes(d->status & 256)); tv(15);
        add("LINK "); add(yes(d->status & 1)); add("   ENABLED "); add(yes(d->status & 2)); tv(16);
        add("OVERCURRENT "); add(yes(d->status & 8)); tv(17);
    } else if (!port && (d->kinds & EVO_USB_HUB)) {
        add("HUB PORTS "); dec(bus.ports); tv(15);
        if (bus.hub_valid) {
            add("LOCAL POWER LOST "); add(yes(bus.hub_status & 1)); tv(16);
            add("OVERCURRENT "); add(yes(bus.hub_status & 2)); tv(17);
        } else row(16,"NO HUB STATUS REPORTED");
    } else {
        row(15,"5V SENSE IS AT EVO ONLY");
        row(16,"USE METER AT KEYBOARD");
    }
    if (port && (d->kinds & EVO_USB_HUB)) row(18,"NESTED HUB NOT SCANNED");
    else if (bus.ports) row(18,"UP/DOWN  CHANGE PORT");
}

static void timeline(void)
{
    row(3,"SEC    NODE EVENT   NEWEST TOP");
    for (unsigned i=0;i<ROWS && i+offset<count();++i) {
        const EvoUsbEvent_t *e = &history[(recorded-1-offset-i)%HISTORY];
        event(e,false); tv(4+i);
    }
    if (count()) {
        add("TOP STAGE  "); add(stage(history[(recorded-1-offset)%HISTORY].stage)); tv(16);
    }
    add("EVENTS "); dec(count()); add("  LOST "); dec(lost); tv(17);
    row(18,"UP/DOWN  SCROLL HISTORY");
}

static void hubs(void)
{
    if (!(bus.device[0].kinds & EVO_USB_HUB)) {
        row(4,"NO USB HUB DETECTED");
        row(7,"TRY THE HUB WITH NO LOAD.");
        row(9,"ADD ONE DEVICE AT A TIME.");
        row(11,"CHECK PAGE 3 FOR FAILURES.");
        row(13,"A Y CABLE MAY PASS DATA");
        row(14,"WITHOUT A VISIBLE HUB.");
        return;
    }
    add("PORTS "); dec(bus.advertised_ports); add("  SWITCH "); add(power_mode(bus.hub_flags)); tv(3);
    add("OC "); add(oc_mode(bus.hub_flags)); add("   DELAY "); dec(bus.power_good_units*2); add("ms"); tv(4);
    add("HUB "); dec(bus.hub_current_ma); add("mA   FLAGS "); hex(bus.hub_flags); tv(5);
    if (!bus.ports) {
        row(8,"PORTS NOT SCANNED");
        row(10,"ONE FULL SPEED HUB SUPPORTED");
        row(11,"UP TO 7 PORTS / NO CASCADES");
        return;
    }
    if (bus.hub_valid) {
        add("HUB OC "); add(yes(bus.hub_status & 2));
        add("  PWR LOST "); add(yes(bus.hub_status & 1)); tv(6);
    } else row(6,"HUB STATUS NOT REPORTED");
    row(8,"    PWR LINK EN OC   IN PKTS");
    for (unsigned i=1; i<=bus.ports; ++i) {
        const EvoUsbDevice_t *d=bus.device+i;
        node(i); add("  ");
        if (d->status_valid) {
            add(d->status&256 ? " Y   " : " -   ");
            add(d->status&1   ? " Y   " : " -   ");
            add(d->status&2   ? "Y  " : "-  ");
            add(d->status&8   ? "Y   " : "-   ");
            dec(d->packets);
        } else add("WAITING FOR STATUS");
        tv(8+i);
    }
    row(17,"EN ENABLED   OC OVERCURRENT");
    row(18,"PWR IS REPORTED, NOT MEASURED");
}

static void setup(void)
{
    row(3,"LABEL ONE SETUP PER REPORT");
    row(5,field ? "  SAVE THIS RUN" : "> SAVE THIS RUN");
    for (unsigned i=0;i<FIELD_COUNT;++i) {
        add(field==i+1 ? "> " : "  "); add(fields[i]);
        while (pos<18) put(' ');
        add(choices[i][selected[i]]); tv(6+i);
    }
    row(18,"UP/DOWN SELECT   FIRE CHANGE");
}

static bool changed(void) {
    return edited || saved_seq!=bus.sequence || inputs_saved!=inputs();
}

static void draw(void)
{
    evo_clear();
    pos = 0;
    static const char *const titles[] = {"OVERVIEW","DEVICES","HISTORY","HUB","TEST SETUP"};
    add("USB DETECTIVE  "); dec(view+1); add("/5  "); add(titles[view]); tv(1);
    if (!available) {
        row(7,"USB DIAGNOSTICS UNAVAILABLE");
        row(9,"INSTALL THE MATCHING FIRMWARE");
        row(21,"ARM  EXIT");
        return;
    }
    if (view==0) summary();
    if (view==1) details();
    if (view==2) timeline();
    if (view==3) hubs();
    if (view==4) setup();
    if (!attempted) add("AUTO SAVE AFTER 3 SECONDS");
    else if (!saved) add("SD SAVE FAILED - FIRE RETRY");
    else {
        add("SAVED "); add(filename);
        if (changed()) add("  + NEW DATA");
    }
    tv(20);
    row(22,view==4 && field ? "L/R PAGE   FIRE EDIT  ARM EXIT" : "L/R PAGE   FIRE SAVE  ARM EXIT");
}

void game_start(void)
{
    start_ms = last_poll = evo->get_tick();
    sample();
    draw();
}

bool game_frame(void)
{
    uint32_t now = evo->get_tick();
    bool fire = evo_pressed(JOY_FIRE);
    bool quit = evo_quit();
    if (now-last_poll<100 && !fire && !quit &&
        !evo_pressed(JOY_WEST|JOY_EAST|JOY_NORTH|JOY_SOUTH)) return true;
    last_poll=now;
    sample();
    if (available) {
        if (evo_pressed(JOY_WEST)) view = (view+4)%5;
        if (evo_pressed(JOY_EAST)) view = (view+1)%5;
        if (view==1) {
            if (evo_pressed(JOY_NORTH)) port = port ? port-1 : bus.ports;
            if (evo_pressed(JOY_SOUTH)) port = (port+1)%(bus.ports+1);
        }
        if (view==2) {
            if (evo_pressed(JOY_NORTH) && offset) --offset;
            if (evo_pressed(JOY_SOUTH) && offset+1<count()) ++offset;
        }
        if (view==4) {
            if (evo_pressed(JOY_NORTH)) field = field ? field-1 : FIELD_COUNT;
            if (evo_pressed(JOY_SOUTH)) field = (field+1)%(FIELD_COUNT+1);
            if (fire && field) {
                unsigned i=field-1;
                if (!choices[i][++selected[i]]) selected[i]=0;
                edited=true;
                fire=false;
            }
        }
        if (fire || (!attempted && now-start_ms>=3000) ||
            (quit && (!saved || changed()))) save();
    }
    draw();
    return !quit;
}

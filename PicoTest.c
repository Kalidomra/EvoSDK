/* Native PICO9918 diagnostic. Uses scratch VRAM. */
#include "evo_pico9918.h"

static bool banks(EvoPico *p)
{
    uint8_t saved[8], bytes[4];
    static const uint8_t markers[8] = {0x31,0x52,0x73,0x94,0xb5,0xd6,0xf7,0x18};
    static const uint8_t edge[4] = {0x17,0x23,0x45,0x89};
    bool ok = true;
    for (unsigned i = 0; i < 8; ++i)
        if (!evo_pico_read(p, i*0x4000+0x3100, &saved[i], 1)) return false;
    for (unsigned i = 0; i < 8; ++i)
        ok = ok && evo_pico_write(p, i*0x4000+0x3100, &markers[i], 1);
    /* Read through a second path to verify the direct register SVC too. */
    for (unsigned i = 0; i < 8; ++i) {
        p->api->vdp_write_reg(14,(uint8_t)i);
        ok = ok && evo_pico_pair(p,0,0x31) &&
             p->api->port_in(EVO_PORT_PICO9918_DATA) == markers[i];
    }
    p->api->vdp_write_reg(14,0);
    for (unsigned i = 0; i < 8; ++i)
        if (!evo_pico_write(p, i*0x4000+0x3100, &saved[i], 1)) ok = false;
    uint8_t old[4];
    if (!ok || !evo_pico_read(p,0x7ffe,old,4)) return false;
    ok = evo_pico_write(p,0x7ffe,edge,4) && evo_pico_read(p,0x7ffe,bytes,4);
    for (unsigned i = 0; i < 4; ++i) ok = ok && bytes[i] == edge[i];
    return evo_pico_write(p,0x7ffe,old,4) && ok;
}

/* Scratch display pages. The app owns VRAM until the firmware rebuilds the menu. */
static uint8_t page_data[32768];
static uint8_t patch[384];
static uint32_t full_ms,dirty_ms;

static bool match_bytes(EvoPico *p,unsigned a,const uint8_t *want,unsigned n)
{
    uint8_t block[32];
    while(n) {
        unsigned len=n>sizeof block ? sizeof block : n;
        if (!evo_pico_read(p,a,block,len)) return false;
        for(unsigned i=0;i<len;i++) if(block[i]!=want[i]) return false;
        want+=len; a+=len; n-=len;
    }
    return true;
}

static bool partial(EvoPico *p)
{
    /* Same offset in opposite banks plus a run straddling the bank edge. */
    const EvoPicoSpan spans[]={{0x1000,128,patch},{0x3fe0,64,patch+128},
                               {0x5000,192,patch+192}};
    for(unsigned i=0;i<sizeof page_data;i++) page_data[i]=(uint8_t)(i*13+(i>>14));
    for(unsigned i=0;i<sizeof patch;i++) patch[i]=(uint8_t)(0xa5^i);
    uint32_t t=p->api->get_tick();
    if(!evo_pico_write(p,0,page_data,sizeof page_data)) return false;
    full_ms=p->api->get_tick()-t;
    for(unsigned i=0;i<3;i++)
        if(!match_bytes(p,spans[i].address,page_data+spans[i].address,4)) return false;
    t=p->api->get_tick();
    if(!evo_pico_spans(p,spans,3)) return false;
    dirty_ms=p->api->get_tick()-t;
    /* Check the implicit bank before any linear read can reset R14. */
    if(!evo_pico_pair(p,0,0x10) ||
       p->api->port_in(EVO_PORT_PICO9918_DATA)!=patch[0]) return false;
    for(unsigned i=0;i<3;i++) {
        unsigned a=spans[i].address,b=a+spans[i].size;
        if(!match_bytes(p,a,spans[i].data,spans[i].size) ||
           !match_bytes(p,a-4,page_data+a-4,4) || !match_bytes(p,b,page_data+b,4)) return false;
    }
    return match_bytes(p,0x7ffc,page_data+0x7ffc,4) &&
           !evo_pico_write(p,0x1ffff,patch,2);
}

static bool modes(EvoPico *p)
{
    static const EvoV99Mode all[]={EVO_V99_TEXT1,EVO_V99_TEXT2,EVO_V99_MULTI,
        EVO_V99_G1,EVO_V99_G2,EVO_V99_G3,EVO_V99_G7,EVO_V99_G6,EVO_V99_G5,EVO_V99_G4};
    for(unsigned i=0;i<sizeof all/sizeof *all;i++) {
        EvoV99Mode m=all[i];
        if(!evo_pico_mode(p,m,0x80,0)) return false;
        if(m==EVO_V99_G4 || m==EVO_V99_G5 || m==EVO_V99_G6 || m==EVO_V99_G7) {
            unsigned pages=(m==EVO_V99_G4 || m==EVO_V99_G5)?4:2;
            for(unsigned j=0;j<pages;j++) if(!evo_pico_page(p,m,j)) return false;
            if(evo_pico_page(p,m,pages)) return false;
        }
    }
    return evo_pico_page(p,EVO_V99_G4,0) && evo_pico_sprites(p,0x1fa00,0x1c000) &&
           evo_pico_reg(p,23,8) && evo_pico_reg(p,23,0) && evo_pico_status(p,2)>=0;
}

#define LIMIT 1024
static bool commands(EvoPico *p)
{
    static const uint8_t expected[]={0x36,0x36,0x36,0x36};
    EvoV99Command point={8,256,0,0,0,0,0,0,EVO_V99_POINT};
    return evo_pico_fill(p,0,0,16,2,0x36,LIMIT) &&
           match_bytes(p,128,expected,4) &&
           evo_pico_copy(p,0,0,8,256,16,2,LIMIT) &&
           match_bytes(p,0x8004,expected,4) &&
           evo_pico_command(p,&point,LIMIT) && evo_pico_wait(p,LIMIT,false) &&
           evo_pico_status(p,7)==3;
}

static bool transfers(EvoPico *p)
{
    uint8_t packed[]={0x12,0x34,0x56,0x78}, pixels[8], logical[]={9,10,11,12};
    const uint8_t result[]={0x9a,0xbc};
    EvoV99Command c={0,0,0,0,8,1,0,0,EVO_V99_HMMC};
    if(!evo_pico_cpu(p,c,packed,4,LIMIT) || !match_bytes(p,0,packed,4)) return false;
    c.opcode=EVO_V99_LMCM;
    if(!evo_pico_cpu(p,c,pixels,8,LIMIT)) return false;
    for(unsigned i=0;i<8;i++) if(pixels[i]!=i+1) return false;
    c.opcode=EVO_V99_LMMC; c.nx=4;
    return evo_pico_cpu(p,c,logical,4,LIMIT) && match_bytes(p,0,result,2);
}

static bool enhanced(EvoPico *p)
{
    const uint16_t rgb[]={0xf00,0x0f0,0x00f,0xfff};
    const uint8_t tables[]={6,0x80};
    if(!evo_pico_f18a(p,true)) return false;
    bool ok=evo_pico_status(p,3)>=0 && evo_pico_regs(p,10,tables,2) &&
        evo_pico_palette(p,60,rgb,4) && evo_pico_layers(p,0x80,1,0x11,3) &&
        evo_pico_scroll(p,1,4,8) && evo_pico_scroll(p,2,8,4) &&
        evo_pico_bitmap(p,0x3000,4,4,16,16,0x80) &&
        evo_pico_sprites(p,0x1b00,0x3800) && !evo_pico_reg(p,54,1);
    if(!evo_pico_f18a(p,false) || !evo_pico_f18a(p,true)) return false;
    /* Reset volatile F18A registers and palette before returning to text. */
    if(!evo_pico_pair(p,0xc0,0xb2)) return false;
    p->f18a=false; /* R50 reset already relocked the base. */
    return ok;
}

static void line(const EvoAPI_t *api,unsigned y,unsigned x,const char *s)
{
    unsigned n=0;
    while(s[n]) n++;
    api->vdp_write(0x1800+y*32+x,(const uint8_t *)s,n);
}
static void timing(const EvoAPI_t *api,unsigned y,uint32_t ms)
{
    char s[]="00000 MS";
    for(int i=4;i>=0;--i) { s[i]=(char)('0'+ms%10); ms/=10; }
    line(api,y,20,s);
}

__attribute__((section(".text.entry")))
void _start(const EvoAPI_t *api)
{
    if(!evo_api_is_compatible(api)) return;
    EvoPico p;
    static const char *const names[]={"R14 EIGHT BANKS","MODES PAGES SPRITES","DIRTY + GUARDS",
        "FILL COPY POINT","CPU TRANSFERS","F18A GRAPHICS","CLOSE"};
    const char *report[7]={"SKIP","SKIP","SKIP","SKIP","SKIP","SKIP","SKIP"};
    bool failed=false;
    api->vdp_init_text();
    line(api,10,3,"PICO9918 TEST RUNNING");
    bool available=evo_pico_open(&p,api);
    if(available) {
        if(evo_pico_v9938(&p)) {
            bool (*const cases[])(EvoPico *)={banks,modes,partial,commands,transfers};
            for(unsigned i=0;i<5;i++) {
                bool ok=cases[i](&p);
                report[i]=ok?(i==1?"SENT":"PASS"):"FAIL";
                if(!ok) {
                    failed=true;
                    evo_pico_reg(&p,46,0);
                    if(i<2) break;
                }
            }
            evo_pico_reg(&p,1,0x80);
            evo_pico_reg(&p,0,0);
            for(unsigned r=8;r<=23;r++) evo_pico_reg(&p,r,0);
        }
        if(api->flags&EVO_API_FLAG_PICO9918) {
            bool ok=enhanced(&p);
            report[5]=ok?"SENT":"FAIL"; failed|=!ok;
        }
        bool closed=evo_pico_close(&p);
        report[6]=closed?"PASS":"FAIL"; failed|=!closed;
    }
    api->vdp_init_text();
    line(api,1,2,"PICO9918  /  EVO API V2");
    line(api,3,2,!available?"NO PICO API":failed?"TEST FAILED":p.v9938?"V9938 CHECKS PASS":"F18A I/O COMPLETE");
    for(unsigned i=0;i<7;i++) {
        line(api,5+i,2,names[i]); line(api,5+i,25,report[i]);
    }
    if(report[2][0]=='P') {
        line(api,14,2,"FULL  32768 BYTES"); timing(api,14,full_ms);
        line(api,15,2,"DIRTY   384 BYTES"); timing(api,15,dirty_ms);
    }
    line(api,18,2,"SENT = I/O ONLY");
    line(api,21,2,"ARM TO EXIT");
    do {
        api->poll_input();
        api->commit_frame(0,0);
    } while(!(api->input[2]&KEY_ARM));
}

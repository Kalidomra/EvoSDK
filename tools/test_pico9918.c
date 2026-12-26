/* gcc -std=c11 -Iinclude tools/test_pico9918.c -o build/test_pico9918 */
#include <assert.h>
#include <string.h>
#include "../PicoTest.c"
static uint8_t ram[131072], regs[64], first, palette[8];
static unsigned pending, addr, writes, selects, colors, fail, status2;
static bool out(uint8_t port,uint8_t v)
{
    if (port == 0xbe) { assert(colors < 8 && (regs[47]&128)); palette[colors++] = v; return true; }
    assert(port == 0xbf);
    if (!pending) { pending=1; first=v; return true; }
    pending=0;
    if (v & 128) {
        if (v == 0x8e) ++selects;
        regs[v & 63] = first;
    } else addr = regs[14]*16384 + (v&63)*256 + first;
    return true;
}
static void direct(uint8_t r,uint8_t v) { out(0xbf,v); out(0xbf,0x80|r); }
static int32_t input(uint8_t port)
{
    if (port==0xbe) { assert(addr < sizeof ram); return ram[addr++]; }
    assert(port==0xbf);
    return regs[15]==1 ? 0xea : regs[15]==2 ? (int)status2 : 0;
}
static bool send(uint16_t off,const uint8_t *data,uint16_t n)
{
    assert(off+n <= 16384 && regs[14]<8);
    if (++writes==fail) return false;
    memcpy(ram+regs[14]*16384+off,data,n);
    return true;
}
int main(void)
{
    EvoAPI_t api={0};
    api.magic=EVO_API_MAGIC;
    api.version=EVO_API_VERSION;
    api.struct_size=EVO_API_V2_BASE_SIZE;
    api.flags=EVO_API_FLAG_EXPANSION_IO|EVO_API_FLAG_LAUNCH_SETTINGS;
    api.port_in=input;
    api.port_out=out;
    api.vdp_write_checked=send;
    api.vdp_write_reg=direct;
    EvoPico p;
    assert(!evo_pico_open(&p,&api));
    api.launch_settings=EVO_NATIVE_PICO_IO|EVO_NATIVE_V9938;
    assert(evo_pico_open(&p,&api) && !evo_pico_f18a(&p,true));
    assert(banks(&p));
    for (unsigned i=0;i<sizeof ram;i++) assert(!ram[i]);
    uint8_t data[]={1,2,3,4};
    EvoPicoSpan runs[]={{0x4001,4,data},{0x5001,2,data},{0x7fff,3,data}};
    selects=writes=0;
    assert(evo_pico_spans(&p,runs,3) && selects==3 && writes==4 && !regs[14]);
    assert(ram[0x8000]==2 && ram[0x8001]==3);
    runs[2].address=0x1ffff;
    assert(!evo_pico_spans(&p,runs,3) && writes==4);
    assert(!evo_pico_write(&p,1,data,UINT32_MAX));
    fail=5;
    assert(!evo_pico_write(&p,0x14000,data,2) && !regs[14]);
    assert(!evo_pico_reg(&p,24,0) && !evo_pico_reg(&p,47,1));
    assert(evo_pico_mode(&p,EVO_V99_G7,0xc0,0x80) && regs[0]==14);
    assert(evo_pico_page(&p,EVO_V99_G7,1) && regs[2]==0x3f);
    assert(!evo_pico_page(&p,EVO_V99_G7,2));
    assert(evo_pico_fill(&p,16,257,256,32,0x54,3));
    assert(regs[36]==16 && regs[39]==1 && regs[41]==1 && regs[44]==0x54 && regs[46]==0xc0);
    status2=1;
    assert(!evo_pico_copy(&p,0,0,1,1,16,32,2) && regs[15]==0);
    status2=0;
    assert(evo_pico_copy(&p,0,0,1,1,16,32,2) && regs[46]==0xd0);
    assert(evo_pico_close(&p));
    api.flags |= EVO_API_FLAG_PICO9918;
    api.launch_settings=EVO_NATIVE_PICO_IO;
    assert(evo_pico_open(&p,&api) && !evo_pico_reg(&p,14,1));
    assert(evo_pico_f18a(&p,true) && regs[15]==0);
    assert(!evo_pico_reg(&p,54,1) && !evo_pico_reg(&p,50,0x60));
    assert(!evo_pico_write(&p,16384,data,1));
    assert(evo_pico_scroll(&p,1,23,9) && regs[27]==23 && regs[28]==9);
    uint16_t rgb[]={0xabc,0x123};
    assert(evo_pico_palette(&p,62,rgb,2) && regs[47]==0 && colors==4);
    assert(palette[0]==10 && palette[1]==0xbc && palette[3]==0x23);
    assert(evo_pico_close(&p) && regs[57]==0);
    return 0;
}

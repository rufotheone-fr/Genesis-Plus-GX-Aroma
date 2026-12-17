/* Host simulation of menu transitions without SDL or a running game. */
#include <assert.h>
#include <stdint.h>
#include <string.h>
typedef uint8_t uint8;
typedef uint16_t uint16;
typedef int16_t int16;
static uint32_t ticks;
static uint32_t SDL_GetTicks(void) { return ticks; }
#include "../wiiu/mapping_menu.c"

static unsigned held[WIIU_PHYSICAL_COUNT];
static int ids[WIIU_PHYSICAL_COUNT] = {5,6,-1,-1,-1};
static pad_family_t family;
static int resets;
int wiiu_controls_connected(int c) { return ids[c]>=0; }
int wiiu_pad_instance(int c) { return ids[c]; }
pad_family_t wiiu_pad_family(int c) { return c ? PAD_PRO : family; }
int wiiu_pad_sample(int c, pad_sample_t *s)
{
    *s = (pad_sample_t){.held = ids[c]<0 ? 0 : held[c]};
    return ids[c]>=0;
}
int wiiu_controls_assignment(int p) { return p; }
sega_pad_mode_t wiiu_active_pad(int p) { (void)p; return SEGA_PAD_6B; }
void wiiu_controls_reset_gameplay(void) { resets++; }

static void frame(unsigned buttons, unsigned keys)
{
    static unsigned previous;
    held[0] = buttons;
    assert(!mapping_update(keys,keys & ~previous));
    previous = keys;
}
static void tap(unsigned key)
{
    frame(0,key);
    frame(0,0);
}
static void bind_input(unsigned source, unsigned key)
{
    frame(1,MENU_CONFIRM);
    frame(1,MENU_CONFIRM);
    assert(menu.state==CAPTURE && !menu.candidate);
    frame(0,0);
    frame(source,key);
    frame(0,0);
    frame(0,0);
}

int main(void)
{
    mapping_open_menu();
    frame(0,0);
    tap(MENU_DOWN);
    tap(MENU_RIGHT);
    assert(line_count()==7 && !strcmp(line_name(4),"1") && rows()[6]==INPUT_START);
    tap(MENU_RIGHT);
    assert(line_count()==8 && rows()[4]==INPUT_A && rows()[7]==INPUT_START);
    tap(MENU_RIGHT);
    const char *labels[] = {"A","B","C","X","Y","Z","Start","Mode"};
    for (int i=0;i<8;i++) assert(!strcmp(line_name(i+4),labels[i]));
    for (int i=0;i<7;i++) tap(MENU_DOWN);
    assert(selected_line()==INPUT_A);
    bind_input(16,0);
    assert(pad_sources(profile(),INPUT_A)==24);
    bind_input(16,0);
    assert(pad_sources(profile(),INPUT_A)==24);
    bind_input(2,MENU_BACK);
    assert(menu.state==SHARE);
    tap(MENU_BACK);
    assert(pad_sources(profile(),INPUT_A)==24);
    bind_input(2,MENU_BACK);
    tap(MENU_CONFIRM);
    assert(profile()->lines[1]==(INPUT_A|INPUT_B));
    bind_input(2,MENU_BACK);
    tap(MENU_MINUS);
    assert(profile()->lines[1]==INPUT_A && pad_sources(profile(),INPUT_A)==26);
    tap(MENU_MINUS);
    assert(!pad_sources(profile(),INPUT_A));
    bind_input(1u<<11,MENU_MINUS);
    tap(MENU_MINUS);
    assert(profile()->lines[11]==INPUT_A);
    bind_input(1,MENU_CONFIRM);
    assert(menu.state==SHARE);
    tap(MENU_BACK);
    bind_input(1u<<13,MENU_UP);
    assert(menu.state==SHARE && selected_line()==INPUT_A);
    tap(MENU_BACK);
    tap(MENU_CONFIRM);
    frame(3,MENU_CONFIRM|MENU_BACK);
    frame(0,0);
    assert(menu.state==EDIT && profile()->lines[11]==INPUT_A);
    tap(MENU_CONFIRM);
    ids[0]=-1;
    frame(0,0);
    ids[0]=7;
    frame(0,0);
    assert(menu.state==EDIT);
    for (int i=0;i<5;i++) tap(MENU_UP);
    tap(MENU_CONFIRM);
    tap(MENU_BACK);
    assert(profile()->lines[11]==INPUT_A);
    tap(MENU_CONFIRM);
    tap(MENU_CONFIRM);
    assert(profile()->lines[11]==INPUT_MODE);
    tap(MENU_UP);
    tap(MENU_CONFIRM);
    assert(mapping_testing());
    for (int i=0;i<16;i++) {
        frame(1u<<i,0xffff);
        ticks+=1500;
        frame(1u<<i,0xffff);
        assert(mapping_testing());
    }
    held[1]=1u<<10;
    frame(1u<<11,MENU_MINUS);
    ticks+=1500;
    frame(1u<<11,MENU_MINUS);
    assert(mapping_testing());
    held[1]=0;
    frame(3072,MENU_MINUS|MENU_PREVIEW);
    ticks+=1100;
    frame(0,0);
    assert(mapping_testing() && !menu.progress);
    ids[0]=-1;
    frame(0,0);
    assert(mapping_testing());
    ids[0]=8;
    frame(0,0);
    frame(3072,MENU_MINUS|MENU_PREVIEW);
    ticks+=1199;
    frame(3072,MENU_MINUS|MENU_PREVIEW);
    assert(mapping_testing());
    ticks++;
    frame(3072,MENU_MINUS|MENU_PREVIEW);
    assert(!mapping_testing() && menu.waiting && resets==2);
    frame(0,0);
    family=PAD_WIIMOTE;
    mapping_open_menu();
    frame(0,0);
    tap(MENU_UP);
    tap(MENU_CONFIRM);
    frame(192,MENU_CONFIRM|MENU_BACK);
    frame(0,0);
    assert(menu.state==EDIT);
    puts("OK: order, capture, sharing, transfer, clear, cancel, reconnect, reset, test exit");
    return 0;
}

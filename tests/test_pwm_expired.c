/* Actual FM-1 scanner GPIO writes, externally supplied header via include path.
 * Binary output is compared exactly with shortcut off/on; no hardware. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fm1_gpio.h"
static volatile uint32_t regs[8][16];
#undef FM1_PR
#define FM1_PR(p, r) (regs[(p)][(r) / 4u])
static uint32_t fake_clock, write_cost, captured, rising, latches, pa_writes;
static uint32_t pa_fixed, ph_fixed;
#define PA_OWNED ((1u<<1)|(1u<<3)|(1u<<4)|(1u<<9)|(1u<<10))
#define PH_OWNED ((1u<<6)|(1u<<9))
static uint32_t fake_ticks(void) { return fake_clock++; }
static void emit32(uint32_t v) {
    unsigned char b[4] = {(unsigned char)v,(unsigned char)(v>>8),(unsigned char)(v>>16),(unsigned char)(v>>24)};
    if (fwrite(b, 1, 4, stdout) != 4) abort();
}
static void fake_write(uint32_t port, uint32_t value)
{
    uint32_t old = FM1_PR(port, FM1_OUT);
    if (port == FM1_PA && ((value ^ pa_fixed) & ~PA_OWNED)) abort();
    if (port == FM1_PH && ((value ^ ph_fixed) & ~PH_OWNED)) abort();
    FM1_PR(port, FM1_OUT) = value;
    fake_clock += write_cost;
    emit32(port); emit32(value); /* every actual output store, including unchanged writes */
    if (port == FM1_PA) ++pa_writes;
    if (port == FM1_PA && !(old & 8u) && (value & 8u)) {
        captured = (captured << 1) | ((value >> 4) & 1u); ++rising;
    }
    if (port == FM1_PA && !(old & 2u) && (value & 2u)) {
        if ((value & ((1u<<9)|(1u<<10))) || (FM1_PR(FM1_PH,FM1_OUT) & PH_OWNED)) abort();
        ++latches;
    }
}
#define FM1_INPUT_TICKS() fake_ticks()
#define FM1_INPUT_GPIO_OUT_WRITE(port, value) fake_write((port),(value))
#include "fm1_input.h"
static void set_outputs(uint32_t pa, uint32_t ph)
{
    pa_fixed = pa & ~PA_OWNED; ph_fixed = ph & ~PH_OWNED;
    FM1_PR(FM1_PA, FM1_OUT) = pa_fixed; FM1_PR(FM1_PH, FM1_OUT) = ph_fixed;
#if FM1_INPUT_FAST_SHIFT
    fm1__pa_out_shadow = FM1_PR(FM1_PA, FM1_OUT);
    fm1__ph_out_shadow = FM1_PR(FM1_PH, FM1_OUT);
#endif
}
static void word_cases(void)
{
    const uint32_t seeds[] = {0u,0xffffffffu,0xa5a55a5au};
    for (uint32_t s=0; s<3u; ++s) for (uint32_t w=0; w<65536u; ++w) {
        set_outputs(seeds[s],~seeds[s]); rising=latches=captured=pa_writes=0;
        fm1__sr_word(w);
        if (rising!=16u || latches!=1u || pa_writes!=50u || captured!=w) abort();
    }
}
static void emit_bytes(const volatile uint8_t *p, uint32_t n)
{ for (uint32_t i=0;i<n;++i) if (putchar(p[i])==EOF) abort(); }
static void scanner_cases(uint32_t cost)
{
    memset((void*)regs,0,sizeof regs); memset((void*)&fm1_in,0,sizeof fm1_in);
    memset(fm1_led,0,sizeof fm1_led); memset(fm1_led_mid,0,sizeof fm1_led_mid);
    memset(fm1_led_dim,0,sizeof fm1_led_dim); memset(fm1_led_bg,0,sizeof fm1_led_bg);
    set_outputs(0xa5a55a5au,0x5a5aa5a5u); fm1__tick_col=0u; write_cost=cost; fm1_led_bg_ns=2000u;
    for (uint32_t i=0;i<FM1_NENC;++i) fm1_in.enc_prev[i]=fm1_in.enc_last[i]=0xffu;
    for (uint32_t i=0;i<FM1_NCOL;++i) {
        fm1_led[i]=i%3u==0u?2u:0u; fm1_led_mid[i]=i%4u==0u?6u:i%4u==1u?4u:0u;
        fm1_led_dim[i]=i%3u==1u?8u:i%3u==2u?6u:0u; fm1_led_bg[i]=i%2u?16u:0u;
    }
    for (uint32_t t=0;t<880u;++t) {
        uint32_t p=fm1__tick_col,n=(p+1u)%FM1_NCOL,raw=((t/11u)*13u+p*7u)&63u;
        uint32_t expected=0xffffu^(1u<<n)^(n<2u?1u<<(11u+n):0u);
        /* An unrelated writer changes PA/PH OUT between scans; preserve it. */
        pa_fixed = (0xa5a55a5au ^ (t * 0x10201u)) & ~PA_OWNED;
        ph_fixed = (0x5a5aa5a5u ^ (t * 0x20401u)) & ~PH_OWNED;
        FM1_PR(FM1_PA,FM1_OUT) = (FM1_PR(FM1_PA,FM1_OUT) & PA_OWNED) | pa_fixed;
        FM1_PR(FM1_PH,FM1_OUT) = (FM1_PR(FM1_PH,FM1_OUT) & PH_OWNED) | ph_fixed;
        FM1_PR(FM1_PA,FM1_IN)=~((raw&1u)|((raw&0x1eu)<<4));
        FM1_PR(FM1_PB,FM1_IN)=~((raw&0x20u)<<2);
        fake_clock=0xffffff00u+t*2400u; rising=latches=captured=pa_writes=0;
        fm1_input_tick();
        if (rising!=16u || latches!=1u || captured!=expected || fm1__tick_col!=n || fm1_in.raw[p]!=raw) abort();
        emit32(fm1_in.notes);emit32(fm1_in.buttons);emit32(fm1_in.pressed);emit32(fm1_in.released);
        emit32(fm1_in.notes_pressed);emit32(fm1_in.frames);emit_bytes(fm1_in.raw,FM1_NCOL);
        emit_bytes(fm1_in.cnt,FM1_NKEY);emit_bytes(fm1_in.enc_prev,FM1_NENC);
        emit_bytes(fm1_in.enc_last,FM1_NENC);emit_bytes(fm1_in.enc_rest,FM1_NENC);
        for(uint32_t k=0;k<FM1_NENC;++k) {emit32(fm1_in.enc_still[k]);emit32((uint8_t)fm1_in.enc_sub[k]);emit32((uint16_t)fm1_in.enc_steps[k]);}
    }
}
static void pwm_no_resurrection_cases(void)
{
    /* All 5-bit LED masks, including overlap, at varied on/off thresholds. */
    for (uint32_t lit=0; lit<32u; ++lit)
      for (uint32_t mid0=0; mid0<32u; ++mid0)
       for (uint32_t dim0=0; dim0<32u; ++dim0)
        for (uint32_t bg0=0; bg0<32u; ++bg0) {
            uint32_t mid=mid0&~lit,dim=dim0&~lit&~mid,bg=bg0&~lit&~mid&~dim;
            uint32_t tm=mid?360u:0u,ta=dim?96u:0u,tb=bg?48u:0u;
            uint32_t span=tm>ta?tm:ta;if(tb>span)span=tb;
            const uint32_t times[]={0u,47u,48u,95u,96u,359u,360u,361u,1573u};
            int zero=0;
            for(uint32_t j=0;j<sizeof times/sizeof times[0];++j) {
                uint8_t x=fm1__led_pwm_priority_mask_at(lit,mid,dim,bg,times[j],tm,ta,tb,span);
                uint8_t y=fm1_led_pwm_mask_at(lit,mid,dim,bg,times[j],tm,ta,tb);
                if(x!=y || (zero && x))abort();
                if(!x)zero=1;
            }
        }
}
int main(void)
{
    pwm_no_resurrection_cases();
    word_cases(); scanner_cases(1u); scanner_cases(8u);
    return ferror(stdout)?1:0;
}

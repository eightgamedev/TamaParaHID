/*
 * Tamagotchi Paradise input forwarder.
 *
 * Loaded into the device's RAM from the download screen and started there (nothing is written to flash).
 * Reads the three keys, the wheel press and the wheel's encoder and sends them to the PC over UART1.
 * Pressing C returns to the Paradise menu (nothing is written to flash).
 *
 * The hardware setup and the register addresses follow Paramix Studio (mameise, GPL-3.0-or-later):
 * flash/src/fw.c (startup, UART) and ab/src/app/main.c (wheel encoder).
 *
 * Only constants and locals: no .data/.bss, so nothing has to be copied at load time.
 */
#include "tama_hid_protocol.h"

typedef unsigned int u32;
typedef signed int s32;
typedef unsigned char u8;

#define REG(a) (*(volatile u32*)(a))
#define CLK 0x45000000u
#define UART 0x4000B000u
#define GPIO0 0x40018000u
#define GPIO2 0x4001A000u
#define SYST_CSR REG(0xE000E010u)
#define SYST_RVR REG(0xE000E014u)
#define SYST_CVR REG(0xE000E018u)

#define CORE_HZ 96000000u
#define DEBOUNCE_MS 15u
#define HEARTBEAT_MS 100u
#define EXIT_HOLD_MS 1000u
#define PARADISE_REBOOT 0x100FF568u

#define U_DATA REG(UART + 0x00)
#define U_IER REG(UART + 0x04)
#define U_FCR REG(UART + 0x08)
#define U_LCR REG(UART + 0x0C)
#define U_LSR REG(UART + 0x14)
#define U_FDR REG(UART + 0x28)
#define U_CTRL REG(UART + 0x30)

static void wdt_off(void) {
    REG(0x4000900Cu) = 0x5AFA55AAu;
    REG(0x40009000u) = 0x5AFA0000u;
    REG(0x40008000u) = 0x5AFA0000u;
    REG(0x40008004u) = 0x5AFA0002u;
    REG(0x40008008u) = 0x5AFA00FFu;
    REG(0x4000800Cu) = 0x5AFA55AAu;
}

static void wdt_feed(void) {
    REG(0x4000800Cu) = 0x5AFA55AAu;
    REG(0x4000900Cu) = 0x5AFA55AAu;
}

static void clock_init(void) {
    REG(CLK + 0x00) |= 1u;
    REG(CLK + 0x0C) = 0;
    REG(CLK + 0x00) = 0x41u;
    {
        u32 r = (REG(CLK + 0x34) & 0xF00u) | 0xA55A0000u;
        REG(CLK + 0x04) = r;
    }
    REG(CLK + 0x18) = 0x21u;
    REG(CLK + 0x50) = 0;
    REG(CLK + 0x10C) = 0x001FFFFDu;
    REG(CLK + 0x110) = 0;
    REG(CLK + 0x108) = 0;
    REG(CLK + 0x10) = 0;
    REG(CLK + 0x00) |= 0x10u;
    while (!((REG(CLK + 0x08) >> 4) & 1u)) {
    }
    REG(CLK + 0x00) |= 0x4000u;
    REG(CLK + 0x04) &= ~1u;
    REG(CLK + 0x00) |= 0x8000u;
    while (!((REG(CLK + 0x08) >> 6) & 1u)) {
    }
    {
        u32 r = (REG(CLK + 0x0C) & ~7u) | 4u;
        REG(CLK + 0x0C) = r;
    }
    while (((REG(CLK + 0x0C) >> 4) & 7u) != (REG(CLK + 0x0C) & 7u)) {
    }
    REG(CLK + 0x100) = 0x00157EB7u;
}

static void pin_set(u8 id, u8 mode) { *(volatile u8*)(0xE000E400u + id) = (u8)(mode << 4); }

static void pin_mux(void) {
    static const u8 m12[] = {6,    7,    8,    9,    0xf,  0x10, 0x11, 0x12, 0x13, 0x14, 0x19,
                             0x1f, 0x20, 0x22, 0x24, 0x25, 0x2e, 0x2f, 0x35, 0x36, 0x1a, 0x1b,
                             0x1c, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x3a, 0x3f};
    static const u8 m8[] = {0, 1, 2, 3};
    static const u8 m4[] = {0x15, 0x17};
    for (unsigned i = 0; i < sizeof m12; i++) pin_set(m12[i], 0xC);
    for (unsigned i = 0; i < sizeof m8; i++) pin_set(m8[i], 0x8);
    for (unsigned i = 0; i < sizeof m4; i++) pin_set(m4[i], 0x4);
}

static void uart_init(void) {
    U_LCR = 0x83;
    U_DATA = 0x1A;
    U_IER = 0x00;
    U_LCR = 0x03;
    U_FDR = 0x100;
    U_FCR = 0x07;
    U_CTRL = 0xC1;
}

static void uart_put(u8 c) {
    while (!(U_LSR & 0x20u)) {
    }
    U_DATA = c;
}

static void send_frame(u8 buttons, u8 wheel) {
    uart_put(TAMA_HID_SYNC);
    uart_put(buttons);
    uart_put(wheel);
    uart_put((u8)TAMA_HID_CHECKSUM(buttons, wheel));
}

/* P0.8 wheel press, P0.9 A, P0.10 C, P0.11 B, all active low */
static u8 read_buttons(void) {
    u32 d = REG(GPIO0 + 0x00);
    u8 b = 0;
    if (!(d & (1u << 9))) b |= TAMA_HID_BTN_A;
    if (!(d & (1u << 11))) b |= TAMA_HID_BTN_B;
    if (!(d & (1u << 10))) b |= TAMA_HID_BTN_C;
    if (!(d & (1u << 8))) b |= TAMA_HID_BTN_WHEEL;
    return b;
}

static void return_to_paradise(u8 wheel) {
    send_frame(0, wheel);
    for (u32 guard = 0; guard < 100000u && !(U_LSR & 0x40u); guard++) {
    }

    REG(0x20000FF8u) = 0;
    REG(0x20000FFCu) = 0x4C584D50u;
    for (u32 guard = 0; read_buttons() && guard < 20000000u; guard++) {
        if ((guard & 0xFFFFu) == 0) wdt_feed();
    }

    SYST_CSR = 0;
    __asm__ volatile("cpsid i" ::: "memory");
    REG(0x4002F004u) = 0x60011000u;
    REG(0x4002F000u) = 3u;
    ((void (*)(void))(PARADISE_REBOOT | 1u))();
    for (;;) {
    }
}

void Reset_Handler(void) {
    /* quadrature step for (previous << 2 | now) of the two encoder pins */
    static const signed char qd[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

    wdt_off();
    REG(0x20000000u) = 0;
    REG(0x20000004u) = 0;
    REG(0x20000008u) = 0;
    REG(0x2000000Cu) = 0;
    clock_init();
    REG(CLK + 0x20) = 0x40u;
    pin_mux();
    uart_init();

    REG(GPIO0 + 0x04) &= ~((1u << 8) | (1u << 9) | (1u << 10) | (1u << 11));
    REG(GPIO2 + 0x04) &= ~3u;

    SYST_RVR = CORE_HZ / 1000u - 1u;
    SYST_CVR = 0;
    SYST_CSR = 5u; /* core clock, no interrupt: COUNTFLAG (bit 16) marks each millisecond */

    u8 stable_buttons = read_buttons();
    u8 candidate = stable_buttons;
    u32 stable_ms = 0;
    u32 c_hold_ms = 0;
    u32 enc_last = REG(GPIO2) & 3u;
    s32 enc_acc = 0;
    u8 wheel = 0;
    u8 sent_buttons = stable_buttons & (u8)~TAMA_HID_BTN_C;
    u8 sent_wheel = wheel;
    u32 since_sent = 0;

    send_frame(sent_buttons, sent_wheel);
    for (;;) {
        wdt_feed();

        u32 enc = REG(GPIO2) & 3u;
        if (enc != enc_last) {
            enc_acc += qd[(enc_last << 2) | enc];
            enc_last = enc;
        }
        if (enc_acc >= 4) {
            enc_acc -= 4;
            wheel++;
        } else if (enc_acc <= -4) {
            enc_acc += 4;
            wheel--;
        }

        if (!(SYST_CSR & 0x10000u)) continue;

        u8 raw = read_buttons();
        if (raw != candidate) {
            candidate = raw;
            stable_ms = 0;
        } else if (stable_ms < DEBOUNCE_MS && ++stable_ms == DEBOUNCE_MS) {
            stable_buttons = candidate;
        }

        if (stable_buttons == TAMA_HID_BTN_C) {
            if (c_hold_ms < EXIT_HOLD_MS && ++c_hold_ms == EXIT_HOLD_MS) return_to_paradise(wheel);
        } else {
            c_hold_ms = 0;
        }

        u8 report_buttons = stable_buttons & (u8)~TAMA_HID_BTN_C;
        if (report_buttons != sent_buttons || wheel != sent_wheel || ++since_sent >= HEARTBEAT_MS) {
            send_frame(report_buttons, wheel);
            sent_buttons = report_buttons;
            sent_wheel = wheel;
            since_sent = 0;
        }
    }
}

__attribute__((section(".vectors"), used)) const void* const g_vectors[] = {(void*)0x1801F000u,
                                                                           (void*)Reset_Handler};

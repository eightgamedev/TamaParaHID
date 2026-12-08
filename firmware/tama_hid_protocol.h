#ifndef TAMA_HID_PROTOCOL_H
#define TAMA_HID_PROTOCOL_H

/*
 * Frame sent by the Paradise to the PC over UART1 (460800 baud, 8N1).
 * Shared by the device program (C) and the PC tools (C++).
 *
 *   byte 0: TAMA_HID_SYNC
 *   byte 1: buttons, one bit per key (1 = pressed)
 *   byte 2: wheel counter, +1 per detent up, -1 per detent down (wraps at 256)
 *   byte 3: TAMA_HID_CHECKSUM(buttons, wheel)
 */

#define TAMA_HID_BAUD 460800u
#define TAMA_HID_SYNC 0xA5u
#define TAMA_HID_FRAME_SIZE 4u

#define TAMA_HID_BTN_A 1u
#define TAMA_HID_BTN_B 2u
#define TAMA_HID_BTN_C 4u
#define TAMA_HID_BTN_WHEEL 8u

#define TAMA_HID_CHECKSUM(buttons, wheel) ((TAMA_HID_SYNC ^ (buttons) ^ (wheel)) & 0xFFu)

#endif

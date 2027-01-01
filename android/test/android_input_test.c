/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 * What the game reads of each controller: the pads, each on its own, and the glass and the lower screen with one of them (issue #21). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "android_input.h"
int isaac_native_pad_state(int slot, uint8_t *out);
void isaac_input_key(uint32_t vk, uint32_t sc, int ext, int down) { (void)vk; (void)sc; (void)ext; (void)down; }
static int bad, n;
static void is(const char *what, int got, int want) { ++n; if (got != want) { ++bad; printf("BAD %s: %x, not %x\n", what, got, want); } }
static int b(int slot) { uint8_t o[16]; if (!isaac_native_pad_state(slot, o)) return -1; return o[4] | o[5] << 8; }
static int lx(int slot) { uint8_t o[16]; int16_t v; if (!isaac_native_pad_state(slot, o)) return -1; memcpy(&v, o + 8, 2); return v; }

int main(void) {
    is("nothing connected: the first is there all the same", b(0), 0); is("and no more", b(1), -1); is("nor", b(3), -1); is("beyond", b(4), -1); is("before", b(-1), -1);
    /* alone, as ever: glass, pad and panel are one */
    android_input_set(0, 20000, 0, 0, 0, 0x1000, 0, 0); android_input_pad(0, 0, 0, 0, 0, 0x200, 0, 0); android_input_set(2, 0, 0, 0, 0, 0x20, 0, 0);
    is("all together", b(0), 0x1220); is("the thumb walks", lx(0), 20000);
    android_input_front(2); is("with somebody who is not there: still the first", b(0), 0x1220);
    /* three places */
    android_input_there(7); android_input_front(0); android_input_pad(1, 30000, 0, 0, 0, 0x1, 0, 0); android_input_pad(2, 0, 0, 0, 0, 0x2, 0, 0);
    is("this device", b(0), 0x1220); is("the second", b(1), 0x1); is("walks on their own", lx(1), 30000); is("the third", b(2), 0x2); is("the fourth is not there", b(3), -1);
    android_input_front(2); is("the glass goes with the third", b(2), 0x1022); is("not with the first", b(0), 0x200); is("nor the second", b(1), 1); is("whose", android_input_front_now(), 2);
    android_input_there(3); is("the third goes", b(2), -1); is("and the glass is not lost", b(0), 0x1220);
    android_input_there(7); android_input_front(ANDROID_INPUT_ALL); is("online, all as one: 1", b(0), 0x1223); is("2", b(1), 0x1223); is("3", b(2), 0x1223); is("but not where there is nobody", b(3), -1);
    is("whoever walks", lx(2), 30000); android_input_pad(1, 0, 0, 0, 0, 0, 0, 0); is("and the thumb", lx(2), 20000); is("  for all", lx(1), 20000); android_input_pad(1, 30000, 0, 0, 0, 0x1, 0, 0);
    android_input_there(1); is("and with the option off, the one there is", b(0), 0x1223);
    android_input_front(0); is("out of the room, each their own again", b(0), 0x1220);
    android_input_front(9); is("a place that does not exist", android_input_front_now(), 0); android_input_front(-1); is("unplugged", android_input_front_now(), 0);
    android_input_there(0); is("this device is always there", b(0), 0x1220);
    printf("android_input_test: %d checks, %d bad\n", n, bad);
    return bad != 0;
}

/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only
 * Whose things the touch buttons show: those of who holds the device, not of the first in the list (issue #6). */
#include <stdio.h>
#include <string.h>
#include "duo_player.h"

static uint32_t mem[0x10000];
static uint32_t rd(uint32_t a) { return a / 4u < sizeof mem / sizeof *mem && !(a & 3u) ? mem[a / 4u] : 0; }
static int bad, n;
static void is(const char *what, uint32_t got, uint32_t want) { ++n; if (got != want) { ++bad; printf("BAD %s: %x, not %x\n", what, got, want); } }

int main(void) {
    const uint32_t list = 0x100u, host = 0x12000u, me = 0x16000u, esau = 0x1a000u, limit = sizeof mem;
    mem[list / 4] = host; mem[list / 4 + 1] = me; mem[list / 4 + 2] = esau;
    mem[(host + DUO_PLAYER_PAD) / 4] = 3; mem[(me + DUO_PLAYER_PAD) / 4] = 1; mem[(esau + DUO_PLAYER_PAD) / 4] = 1;
    is("the guest of a room", duo_player_mine(rd, list, list + 8, 1, limit), me);
    is("the host", duo_player_mine(rd, list, list + 8, 3, limit), host);
    is("Jacob, not Esau", duo_player_mine(rd, list, list + 12, 1, limit), me);
    is("not known yet: the first", duo_player_mine(rd, list, list + 8, -1, limit), host);
    is("nobody has it: the first", duo_player_mine(rd, list, list + 8, 7, limit), host);
    is("alone, whatever was left from before", duo_player_mine(rd, list, list + 4, 1, limit), host);
    mem[(host + DUO_PLAYER_PAD) / 4] = 0;
    is("controller 0 is one too", duo_player_mine(rd, list, list + 8, 0, limit), host);
    is("no list", duo_player_mine(rd, 0, 0, 1, limit), 0);
    is("backwards", duo_player_mine(rd, list + 8, list, 1, limit), 0);
    is("crooked", duo_player_mine(rd, list, list + 6, 1, limit), 0);
    is("too long to be one", duo_player_mine(rd, list, list + 68, 1, limit), 0);
    is("no Esau with Isaac", duo_player_esau(rd, list, list + 12, me, limit), 0);
    mem[(me + DUO_PLAYER_TYPE) / 4] = 19; mem[(esau + DUO_PLAYER_TYPE) / 4] = 20;
    is("Esau, with Jacob", duo_player_esau(rd, list, list + 12, me, limit), esau);
    is("not with the host", duo_player_esau(rd, list, list + 12, host, limit), 0);
    is("nor when he is not there", duo_player_esau(rd, list, list + 8, me, limit), 0);
    mem[(esau + DUO_PLAYER_PAD) / 4] = 3;
    is("nor somebody else's", duo_player_esau(rd, list, list + 12, me, limit), 0);
    mem[(host + DUO_PLAYER_TYPE) / 4] = 19; mem[(host + DUO_PLAYER_PAD) / 4] = 3; mem[(esau + DUO_PLAYER_PAD) / 4] = 3;
    is("two Jacobs: each his own", duo_player_esau(rd, list, list + 12, host, limit), esau);
    is("no Jacob", duo_player_esau(rd, list, list + 12, 0, limit), 0);
    is("no list of Esaus", duo_player_esau(rd, 0, 0, me, limit), 0);
    mem[list / 4] = 0xfffffff0u;
    is("a first that is nowhere", duo_player_mine(rd, list, list + 4, -1, limit), 0);
    is("and it is not asked", duo_player_mine(rd, list, list + 8, 1, limit), me);
    /* issue #21: the keyboard, two pads, and a third that went and came back with another number */
    const uint32_t devs = 0x200u, d0 = 0x2000u, name = 0x8000u;
    const char *names[4] = {"Keyboard", "XInput Controller 1", "XInput Controller 3", "XInput Controller 2"};
    const uint32_t number[4] = {0, 0, 2, 5};
    for (uint32_t i = 0; i < 4; ++i) {
        uint32_t d = d0 + i * 0x800u, s = name + i * 0x40u;
        mem[(devs + 8 * i) / 4] = d; mem[(d + DUO_DEVICE_NUMBER) / 4] = number[i]; mem[(d + DUO_DEVICE_NAME) / 4] = s;
        memcpy(&mem[s / 4], names[i], strlen(names[i]) + 1);
    }
    is("this device's pad, and not the keyboard, with the same number", duo_pad_place(rd, devs, devs + 32, 0), 0);
    is("the third place", duo_pad_place(rd, devs, devs + 32, 2), 2);
    is("the one that came back", duo_pad_place(rd, devs, devs + 32, 5), 1);
    is("the number it had before", duo_pad_place(rd, devs, devs + 32, 1), (uint32_t)-1);
    is("unplugged", duo_pad_place(rd, devs, devs + 32, 0xffffffffu), (uint32_t)-1);
    is("not in the list any more", duo_pad_place(rd, devs, devs + 24, 5), (uint32_t)-1);
    is("no list of devices", duo_pad_place(rd, 0, 0, 0), (uint32_t)-1);
    is("a crooked one", duo_pad_place(rd, devs, devs + 12, 0), (uint32_t)-1);
    mem[(d0 + 0x800u + DUO_DEVICE_NAME) / 4] = 0;
    is("one without a name", duo_pad_place(rd, devs, devs + 32, 0), (uint32_t)-1);
    printf("duo_player_test: %d checks, %d bad\n", n, bad);
    return bad != 0;
}

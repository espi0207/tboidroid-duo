/* TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef DUO_PLAYER_H
#define DUO_PLAYER_H
#include <stdint.h>

#define DUO_PLAYER_PAD  0x161cu        /* Player: their controller, as the game numbers them (h_place, jit_dispatch.c) */
#define DUO_PLAYER_TYPE 0x13c4u        /* Player: which character (what Lua's GetPlayerType gives) */
#define DUO_PLAYER_SIZE 0x17a8u        /* as much of one as is read */

static inline int duo_player_ok(uint32_t p, uint32_t limit) { return p >= 0x10000u && p <= limit - DUO_PLAYER_SIZE; }

/** Who holds this device, out of the game's list of players [begin, end): the first with the controller `mine`. Playing with
 * others the list starts with the host. The first of all if it is not known, 0 if there is no list. */
static inline uint32_t duo_player_mine(uint32_t (*rd)(uint32_t), uint32_t begin, uint32_t end, int mine, uint32_t limit) {
    if (!begin || end <= begin || end - begin > 64u || ((end - begin) & 3u)) return 0;
    if (mine >= 0) for (uint32_t at = begin; at < end; at += 4u) {
        uint32_t q = rd(at);
        if (duo_player_ok(q, limit) && rd(q + DUO_PLAYER_PAD) == (uint32_t)mine) return q;
    }
    uint32_t p = rd(begin);
    return duo_player_ok(p, limit) ? p : 0;
}

/** Esau, if `jacob` is Jacob: the one with the same controller who comes after him. 0 if not: the other characters have nobody
 * with things of their own. */
static inline uint32_t duo_player_esau(uint32_t (*rd)(uint32_t), uint32_t begin, uint32_t end, uint32_t jacob, uint32_t limit) {
    int after = 0;
    if (!jacob || !begin || end <= begin || end - begin > 64u || ((end - begin) & 3u) || rd(jacob + DUO_PLAYER_TYPE) != 19u) return 0;
    for (uint32_t at = begin; at < end; at += 4u) {
        uint32_t q = rd(at);
        if (q == jacob) after = 1;
        else if (after && duo_player_ok(q, limit) && rd(q + DUO_PLAYER_TYPE) == 20u && rd(q + DUO_PLAYER_PAD) == rd(jacob + DUO_PLAYER_PAD)) return q;
    }
    return 0;
}
/** Which of the four pads a player's controller is, from 0, or -1 (issue #21). The game gives each one a new number when it is
 * connected; where it came from is only in its name, "XInput Controller 3". [begin, end): its list of devices, and who counts them. */
#define DUO_DEVICE_NUMBER 0x370u
#define DUO_DEVICE_NAME   0x374u
static inline int duo_pad_place(uint32_t (*rd)(uint32_t), uint32_t begin, uint32_t end, uint32_t number) {
    if (!begin || end <= begin || end - begin > 256u || ((end - begin) & 7u)) return -1;
    for (uint32_t at = begin; at < end; at += 8u) {
        uint32_t d = rd(at), name = d ? rd(d + DUO_DEVICE_NAME) : 0;
        if (!name || rd(d + DUO_DEVICE_NUMBER) != number || rd(name) != 0x706e4958u || rd(name + 12u) != 0x656c6c6fu) continue;      /* "XInp", "olle" */
        uint32_t n = (rd(name + 16u) >> 16 & 0xffu) - '1';
        if (n < 4u) return (int)n;
    }
    return -1;
}
#endif
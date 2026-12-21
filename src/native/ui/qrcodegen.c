/* Compact ISO/IEC 18004 QR Code encoder (Byte mode, Versions 1..6, ECC Medium). */
#include "qrcodegen.h"
#include <stdlib.h>
#include <string.h>

typedef struct QrVerInfo {
    int ver, size, total_cw, ecc_cw, num_blocks, align_pos;
} QrVerInfo;

/* ISO/IEC 18004 Table 9 for ECC Level M (Versions 1..6). */
static const QrVerInfo VER_M[6] = {
    {1, 21,  26, 10, 1,  0},
    {2, 25,  44, 16, 1, 18},
    {3, 29,  70, 26, 1, 22},
    {4, 33, 100, 18, 2, 26},
    {5, 37, 134, 24, 2, 30},
    {6, 41, 172, 16, 4, 34},
};

static uint8_t gf_mul(uint8_t a, uint8_t b) {
    uint8_t res = 0;
    for (int i = 0; i < 8; i++) {
        if (b & 1u) res ^= a;
        bool hi = (a & 0x80u) != 0;
        a = (uint8_t)(a << 1);
        if (hi) a ^= 0x1Du; /* x^8 + x^4 + x^3 + x^2 + 1 (0x11D) */
        b >>= 1;
    }
    return res;
}

static void rs_compute(const uint8_t *data, int data_len, int ecc_len, uint8_t *ecc_out) {
    uint8_t gen[32] = {0};
    gen[ecc_len - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < ecc_len; i++) {
        for (int j = 0; j < ecc_len; j++) {
            gen[j] = gf_mul(gen[j], root);
            if (j + 1 < ecc_len) gen[j] ^= gen[j + 1];
        }
        root = gf_mul(root, 2);
    }
    memset(ecc_out, 0, (size_t)ecc_len);
    for (int i = 0; i < data_len; i++) {
        uint8_t factor = data[i] ^ ecc_out[0];
        memmove(ecc_out, ecc_out + 1, (size_t)(ecc_len - 1));
        ecc_out[ecc_len - 1] = 0;
        for (int j = 0; j < ecc_len; j++) ecc_out[j] ^= gf_mul(gen[j], factor);
    }
}

static void append_bits(uint8_t *buf, int *bit_len, uint32_t val, int nbits) {
    for (int i = nbits - 1; i >= 0; i--) {
        int pos = (*bit_len)++;
        if ((val >> i) & 1u) buf[pos >> 3] |= (uint8_t)(1u << (7 - (pos & 7)));
    }
}

static void set_fn(uint8_t *mod, uint8_t *is_fn, int size, int x, int y, bool dark) {
    if (x < 0 || y < 0 || x >= size || y >= size) return;
    mod[y * size + x] = dark ? 1u : 0u;
    is_fn[y * size + x] = 1u;
}

static void draw_finder(uint8_t *mod, uint8_t *is_fn, int size, int cx, int cy) {
    for (int dy = -4; dy <= 4; dy++) {
        for (int dx = -4; dx <= 4; dx++) {
            int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
            set_fn(mod, is_fn, size, cx + dx, cy + dy, d != 2 && d != 4);
        }
    }
}

static void draw_align(uint8_t *mod, uint8_t *is_fn, int size, int cx, int cy) {
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            int d = abs(dx) > abs(dy) ? abs(dx) : abs(dy);
            set_fn(mod, is_fn, size, cx + dx, cy + dy, d != 1);
        }
    }
}

static void draw_format_bits(uint8_t *mod, uint8_t *is_fn, int size, int mask) {
    /* ECC Level M format indicator = 00 (0), 5-bit data = (0 << 3) | mask */
    int data = mask & 7;
    int rem = data;
    for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = ((data << 10) | rem) ^ 0x5412;
    for (int i = 0; i <= 5; i++) set_fn(mod, is_fn, size, 8, i, ((bits >> i) & 1) != 0);
    set_fn(mod, is_fn, size, 8, 7, ((bits >> 6) & 1) != 0);
    set_fn(mod, is_fn, size, 8, 8, ((bits >> 7) & 1) != 0);
    set_fn(mod, is_fn, size, 7, 8, ((bits >> 8) & 1) != 0);
    for (int i = 9; i < 15; i++) set_fn(mod, is_fn, size, 14 - i, 8, ((bits >> i) & 1) != 0);
    for (int i = 0; i < 8; i++) set_fn(mod, is_fn, size, size - 1 - i, 8, ((bits >> i) & 1) != 0);
    for (int i = 8; i < 15; i++) set_fn(mod, is_fn, size, 8, size - 15 + i, ((bits >> i) & 1) != 0);
    set_fn(mod, is_fn, size, 8, size - 8, true); /* dark module */
}

static bool mask_bit(int mask, int x, int y) {
    switch (mask) {
    case 0: return ((x + y) & 1) == 0;
    case 1: return (y & 1) == 0;
    case 2: return (x % 3) == 0;
    case 3: return ((x + y) % 3) == 0;
    case 4: return (((x / 3) + (y / 2)) & 1) == 0;
    case 5: return ((x * y) % 2 + (x * y) % 3) == 0;
    case 6: return ((((x * y) % 2) + ((x * y) % 3)) & 1) == 0;
    default: return ((((x + y) % 2) + ((x * y) % 3)) & 1) == 0;
    }
}

static int penalty_score(const uint8_t *m, int size) {
    int score = 0;
    for (int y = 0; y < size; y++) {
        int run = 1;
        for (int x = 1; x < size; x++) {
            if (m[y * size + x] == m[y * size + x - 1]) { if (++run == 5) score += 3; else if (run > 5) score += 1; }
            else run = 1;
        }
    }
    for (int x = 0; x < size; x++) {
        int run = 1;
        for (int y = 1; y < size; y++) {
            if (m[y * size + x] == m[(y - 1) * size + x]) { if (++run == 5) score += 3; else if (run > 5) score += 1; }
            else run = 1;
        }
    }
    for (int y = 0; y < size - 1; y++) {
        for (int x = 0; x < size - 1; x++) {
            uint8_t c = m[y * size + x];
            if (c == m[y * size + x + 1] && c == m[(y + 1) * size + x] && c == m[(y + 1) * size + x + 1]) score += 3;
        }
    }
    int dark = 0;
    for (int i = 0; i < size * size; i++) dark += m[i];
    int total = size * size;
    int k = abs(dark * 20 - total * 10) / total;
    score += k * 10;
    return score;
}

bool awm_qr_encode_text(const char *text, AwmQrCode *out) {
    if (!text || !text[0] || !out) return false;
    memset(out, 0, sizeof(*out));
    size_t len = strlen(text);
    const QrVerInfo *vi = NULL;
    for (int i = 0; i < 6; i++) {
        int data_cw = VER_M[i].total_cw - VER_M[i].ecc_cw * VER_M[i].num_blocks;
        /* Byte mode header = 4 bits mode + 8 bits length = 12 bits -> needs len + 2 bytes */
        if ((int)len * 8 + 12 <= data_cw * 8) { vi = &VER_M[i]; break; }
    }
    if (!vi) return false;

    int data_cw = vi->total_cw - vi->ecc_cw * vi->num_blocks;
    uint8_t data[256] = {0};
    int bit_len = 0;
    append_bits(data, &bit_len, 0x4u, 4); /* Byte mode */
    append_bits(data, &bit_len, (uint32_t)len, 8);
    for (size_t i = 0; i < len; i++) append_bits(data, &bit_len, (uint8_t)text[i], 8);
    int cap_bits = data_cw * 8;
    int term = cap_bits - bit_len; if (term > 4) term = 4;
    append_bits(data, &bit_len, 0, term);
    while (bit_len & 7) append_bits(data, &bit_len, 0, 1);
    for (int pad = 0; bit_len < cap_bits; pad++) append_bits(data, &bit_len, (pad & 1) ? 0x11u : 0xECu, 8);

    /* Split into RS blocks & interleave codewords. */
    uint8_t all_cw[256] = {0};
    int blocks = vi->num_blocks, short_data = data_cw / blocks, num_short = blocks - (data_cw % blocks);
    uint8_t ecc_blocks[4][32];
    int data_offsets[4], data_lens[4], off = 0;
    for (int b = 0; b < blocks; b++) {
        int blen = short_data + (b < num_short ? 0 : 1);
        data_offsets[b] = off; data_lens[b] = blen;
        rs_compute(data + off, blen, vi->ecc_cw, ecc_blocks[b]);
        off += blen;
    }
    int cw_idx = 0;
    for (int i = 0; i < short_data + 1; i++) {
        for (int b = 0; b < blocks; b++) {
            if (i < data_lens[b]) all_cw[cw_idx++] = data[data_offsets[b] + i];
        }
    }
    for (int i = 0; i < vi->ecc_cw; i++) {
        for (int b = 0; b < blocks; b++) all_cw[cw_idx++] = ecc_blocks[b][i];
    }

    int size = vi->size;
    uint8_t base[AWM_QR_MAX_SIZE * AWM_QR_MAX_SIZE] = {0};
    uint8_t is_fn[AWM_QR_MAX_SIZE * AWM_QR_MAX_SIZE] = {0};
    for (int i = 0; i < size; i++) {
        set_fn(base, is_fn, size, 6, i, (i & 1) == 0);
        set_fn(base, is_fn, size, i, 6, (i & 1) == 0);
    }
    draw_finder(base, is_fn, size, 3, 3);
    draw_finder(base, is_fn, size, size - 4, 3);
    draw_finder(base, is_fn, size, 3, size - 4);
    if (vi->align_pos) draw_align(base, is_fn, size, vi->align_pos, vi->align_pos);
    draw_format_bits(base, is_fn, size, 0); /* reserve format modules */

    /* Place codewords in standard zigzag order. */
    int total_bits = cw_idx * 8, bi = 0;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < size; vert++) {
            int y = (((right + 1) & 2) == 0) ? (size - 1 - vert) : vert;
            for (int j = 0; j < 2; j++) {
                int x = right - j;
                if (!is_fn[y * size + x]) {
                    bool dark = bi < total_bits && ((all_cw[bi >> 3] >> (7 - (bi & 7))) & 1u) != 0;
                    base[y * size + x] = dark ? 1u : 0u;
                    bi++;
                }
            }
        }
    }

    /* Evaluate masks 0..7 and keep lowest penalty. */
    int best_score = 0x7fffffff;
    uint8_t candidate[AWM_QR_MAX_SIZE * AWM_QR_MAX_SIZE];
    uint8_t fn_copy[AWM_QR_MAX_SIZE * AWM_QR_MAX_SIZE];
    for (int mask = 0; mask < 8; mask++) {
        memcpy(candidate, base, (size_t)(size * size));
        memcpy(fn_copy, is_fn, (size_t)(size * size));
        for (int y = 0; y < size; y++) {
            for (int x = 0; x < size; x++) {
                if (!is_fn[y * size + x] && mask_bit(mask, x, y)) candidate[y * size + x] ^= 1u;
            }
        }
        draw_format_bits(candidate, fn_copy, size, mask);
        int sc = penalty_score(candidate, size);
        if (sc < best_score) {
            best_score = sc;
            out->size = size;
            memcpy(out->modules, candidate, (size_t)(size * size));
        }
    }
    return true;
}

bool awm_qr_get_module(const AwmQrCode *qr, int x, int y) {
    if (!qr || x < 0 || y < 0 || x >= qr->size || y >= qr->size) return false;
    return qr->modules[y * qr->size + x] != 0;
}

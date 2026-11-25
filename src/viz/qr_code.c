#include "qr_code.h"
#include "gfx.h"
#include <string.h>

/* GF(256) multiply with primitive polynomial 0x11D */
static uint8_t gf_mul(uint8_t a, uint8_t b) {
    uint8_t r = 0;
    for (int i = 0; i < 8; i++) {
        if (b & 1u) r ^= a;
        bool hi = (a & 0x80u) != 0;
        a <<= 1;
        if (hi) a ^= 0x1Du;
        b >>= 1;
    }
    return r;
}

static void rs_compute_ecc(const uint8_t *data, size_t data_len, uint8_t *ecc, size_t ecc_len) {
    /* Build generator polynomial (x - a^0)(x - a^1)...(x - a^(ecc_len-1)) */
    uint8_t gen[20];
    memset(gen, 0, sizeof(gen));
    gen[0] = 1;
    uint8_t root = 1;
    for (size_t i = 0; i < ecc_len; i++) {
        for (size_t j = i + 1; j > 0; j--) {
            gen[j] = (uint8_t)(gen[j] ^ gf_mul(gen[j - 1], root));
        }
        root = gf_mul(root, 2);
    }

    memset(ecc, 0, ecc_len);
    for (size_t i = 0; i < data_len; i++) {
        uint8_t factor = (uint8_t)(data[i] ^ ecc[0]);
        memmove(ecc, ecc + 1, ecc_len - 1);
        ecc[ecc_len - 1] = 0;
        for (size_t j = 0; j < ecc_len; j++) {
            ecc[j] ^= gf_mul(gen[j + 1], factor);
        }
    }
}

static void set_func(uint8_t mod[QR_MAX_SIZE][QR_MAX_SIZE],
                     uint8_t is_func[QR_MAX_SIZE][QR_MAX_SIZE],
                     int x, int y, uint8_t v, int sz) {
    if (x >= 0 && y >= 0 && x < sz && y < sz) {
        mod[y][x] = v;
        is_func[y][x] = 1;
    }
}

static void draw_finder(uint8_t mod[QR_MAX_SIZE][QR_MAX_SIZE],
                        uint8_t is_func[QR_MAX_SIZE][QR_MAX_SIZE],
                        int cx, int cy, int sz) {
    for (int dy = -4; dy <= 4; dy++) {
        for (int dx = -4; dx <= 4; dx++) {
            int adx = dx < 0 ? -dx : dx;
            int ady = dy < 0 ? -dy : dy;
            int dist = adx > ady ? adx : ady;
            uint8_t dark = (dist != 2 && dist != 4) ? 1u : 0u;
            set_func(mod, is_func, cx + dx, cy + dy, dark, sz);
        }
    }
}

static void draw_alignment(uint8_t mod[QR_MAX_SIZE][QR_MAX_SIZE],
                           uint8_t is_func[QR_MAX_SIZE][QR_MAX_SIZE],
                           int cx, int cy, int sz) {
    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = -2; dx <= 2; dx++) {
            int adx = dx < 0 ? -dx : dx;
            int ady = dy < 0 ? -dy : dy;
            int dist = adx > ady ? adx : ady;
            set_func(mod, is_func, cx + dx, cy + dy, (dist != 1) ? 1u : 0u, sz);
        }
    }
}

/* Format bits for ECC-L (01) + Mask 0 (000) -> 15-bit BCH + XOR 0x5412 = 0x77C4 */
static void draw_format_bits(uint8_t mod[QR_MAX_SIZE][QR_MAX_SIZE],
                             uint8_t is_func[QR_MAX_SIZE][QR_MAX_SIZE],
                             int sz, uint16_t bits) {
    for (int i = 0; i <= 5; i++) set_func(mod, is_func, 8, i, (uint8_t)((bits >> i) & 1u), sz);
    set_func(mod, is_func, 8, 7, (uint8_t)((bits >> 6) & 1u), sz);
    set_func(mod, is_func, 8, 8, (uint8_t)((bits >> 7) & 1u), sz);
    set_func(mod, is_func, 7, 8, (uint8_t)((bits >> 8) & 1u), sz);
    for (int i = 9; i < 15; i++) set_func(mod, is_func, 14 - i, 8, (uint8_t)((bits >> i) & 1u), sz);

    for (int i = 0; i < 8; i++) set_func(mod, is_func, sz - 1 - i, 8, (uint8_t)((bits >> i) & 1u), sz);
    for (int i = 8; i < 15; i++) set_func(mod, is_func, 8, sz - 15 + i, (uint8_t)((bits >> i) & 1u), sz);
    set_func(mod, is_func, 8, sz - 8, 1u, sz); /* Dark module */
}

bool qr_encode_text(const char *text, qr_matrix_t *out) {
    if (!text || !out) return false;
    size_t len = strlen(text);
    if (len == 0 || len > 53u) return false;

    /* Select Version 2-L (25x25, 34 data bytes, 10 ECC bytes) or Version 3-L (29x29, 55 data, 15 ECC) */
    bool v3 = (len > 32u);
    int sz = v3 ? 29 : 25;
    size_t data_cap = v3 ? 55u : 34u;
    size_t ecc_len  = v3 ? 15u : 10u;

    uint8_t cw[72];
    memset(cw, 0, sizeof(cw));

    /* Bitstream: 4-bit Byte mode (0100) + 8-bit length + bytes + 4-bit terminator */
    size_t bitpos = 0;
    #define PUSH_BITS(val, nbits) do { \
        for (int _b = (nbits) - 1; _b >= 0; _b--) { \
            if (((val) >> _b) & 1u) cw[bitpos >> 3] |= (uint8_t)(0x80u >> (bitpos & 7u)); \
            bitpos++; \
        } \
    } while (0)

    PUSH_BITS(0x4u, 4);
    PUSH_BITS((uint32_t)len, 8);
    for (size_t i = 0; i < len; i++) {
        PUSH_BITS((uint8_t)text[i], 8);
    }
    size_t rem_bits = data_cap * 8u - bitpos;
    PUSH_BITS(0u, (rem_bits < 4u) ? (int)rem_bits : 4);
    while (bitpos & 7u) bitpos++;

    static const uint8_t k_pad[2] = { 0xECu, 0x11u };
    size_t byte_pos = bitpos >> 3;
    for (size_t i = 0; byte_pos < data_cap; i++, byte_pos++) {
        cw[byte_pos] = k_pad[i & 1u];
    }
    #undef PUSH_BITS

    /* Append Reed-Solomon ECC codewords */
    rs_compute_ecc(cw, data_cap, cw + data_cap, ecc_len);
    size_t total_bits = (data_cap + ecc_len) * 8u;

    uint8_t is_func[QR_MAX_SIZE][QR_MAX_SIZE];
    memset(out->modules, 0, sizeof(out->modules));
    memset(is_func, 0, sizeof(is_func));
    out->size = (uint8_t)sz;

    /* Timing patterns */
    for (int i = 0; i < sz; i++) {
        set_func(out->modules, is_func, 6, i, (uint8_t)((i & 1) == 0), sz);
        set_func(out->modules, is_func, i, 6, (uint8_t)((i & 1) == 0), sz);
    }
    /* 3 Finder patterns + 1 Alignment pattern */
    draw_finder(out->modules, is_func, 3, 3, sz);
    draw_finder(out->modules, is_func, sz - 4, 3, sz);
    draw_finder(out->modules, is_func, 3, sz - 4, sz);
    draw_alignment(out->modules, is_func, sz - 7, sz - 7, sz);

    /* Format info: ECC-L + Mask 0 -> 0x77C4 */
    draw_format_bits(out->modules, is_func, sz, 0x77C4u);

    /* Place data + ECC bits in standard upward/downward zigzag + Mask 0 ((x+y)%2 == 0) */
    size_t bi = 0;
    for (int right = sz - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < sz; vert++) {
            for (int j = 0; j < 2; j++) {
                int x = right - j;
                bool upward = (((right + 1) & 2) == 0);
                int y = upward ? (sz - 1 - vert) : vert;
                if (!is_func[y][x]) {
                    uint8_t bit = 0;
                    if (bi < total_bits) {
                        bit = (uint8_t)((cw[bi >> 3] >> (7u - (bi & 7u))) & 1u);
                        bi++;
                    }
                    if (((x + y) & 1) == 0) bit ^= 1u; /* Mask 0 */
                    out->modules[y][x] = bit;
                }
            }
        }
    }

    return true;
}

void qr_render_fb(const qr_matrix_t *qr, uint16_t *fb, int x, int y, int box_px,
                  uint16_t fg_rgb565, uint16_t bg_rgb565) {
    if (!qr || !fb || qr->size == 0 || box_px < qr->size) return;
    /* Reserve a 2-module white quiet zone around all 4 sides for reliable camera scanning */
    int scale = box_px / (qr->size + 4);
    if (scale < 1) scale = 1;
    int total = scale * qr->size;
    int ox = x + (box_px - total) / 2;
    int oy = y + (box_px - total) / 2;

    gfx_fill_rect(fb, x, y, box_px, box_px, bg_rgb565);
    for (int r = 0; r < qr->size; r++) {
        for (int c = 0; c < qr->size; c++) {
            if (qr->modules[r][c]) {
                gfx_fill_rect(fb, ox + c * scale, oy + r * scale, scale, scale, fg_rgb565);
            }
        }
    }
}

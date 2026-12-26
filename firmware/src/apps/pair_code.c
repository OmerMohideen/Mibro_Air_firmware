/* The square code (QR) that the phone app scans to find this watch. It says what the original's code says:
   the Bluetooth address and the name. That text always has 46 letters, so one fixed kind of code is enough:
   version 3 (29 x 29), error correction L, mask 0. */
#include "apps/pair_code.h"

SMALL_CODE_BEGIN

enum { WORDS = 55, CHECKS = 15, LETTERS = 46 };

FAR_DATA u32 pair_code[CODE_SIZE];

FAR static void put(int x, int y, int black) {
    pair_code[y] = (pair_code[y] & ~(1u << x)) | (u32)black << x;
}

/* the places that hold no text: three corners, the dotted lines and the small square */
FAR static int is_frame(int x, int y) {
    return (x < 9 && (y < 9 || y > 20)) || (x > 20 && y < 9) || x == 6 || y == 6 ||
           (x > 19 && x < 25 && y > 19 && y < 25);
}

/* a square of rings around a middle point */
FAR static void rings(int cx, int cy, int r) {
    for (int y = -r; y <= r; y++) {
        for (int x = -r; x <= r; x++) {
            int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, d = ax > ay ? ax : ay;
            if (cx + x >= 0 && cx + x < CODE_SIZE && cy + y >= 0 && cy + y < CODE_SIZE) {
                put(cx + x, cy + y, r == 2 ? d != 1 : d != 2 && d != 4);
            }
        }
    }
}

/* multiplies as the error correction of these codes does */
FAR static u8 times(u8 a, u8 b) {
    int r = 0;
    for (int i = 7; i >= 0; i--) {
        r = r << 1 ^ (r >> 7) * 0x11D ^ (b >> i & 1) * a;
    }
    return r;
}

FAR void make_pair_code(const volatile u8 *address) {
    static const char TEXT[] = "{\"Mac\":\"##:##:##:##:##:##\",\"Name\":\"Mibro Air\"}";
    u8 words[WORDS + CHECKS] = {0x40 | LETTERS >> 4, (LETTERS & 15) << 4}, divider[CHECKS] = {0};
    for (int i = 0, digit = 11; i < LETTERS; i++) {
        int c = TEXT[i];
        if (c == '#') {
            c = address[digit / 2] >> digit % 2 * 4 & 15;
            c += c < 10 ? '0' : 'A' - 10;
            digit--;
        }
        words[1 + i] |= c >> 4;
        words[2 + i] = c << 4;
    }
    for (int i = LETTERS + 2; i < WORDS; i++) {
        words[i] = i & 1 ? 0x11 : 0xEC;
    }

    /* 15 words for error correction: the rest of a division */
    divider[CHECKS - 1] = 1;
    for (int i = 0, root = 1; i < CHECKS; i++, root = times(root, 2)) {
        for (int j = 0; j < CHECKS; j++) {
            divider[j] = times(divider[j], root) ^ (j + 1 < CHECKS ? divider[j + 1] : 0);
        }
    }
    u8 *rest = words + WORDS;
    for (int i = 0; i < WORDS; i++) {
        u8 f = words[i] ^ rest[0];
        for (int j = 0; j < CHECKS; j++) {
            rest[j] = (j + 1 < CHECKS ? rest[j + 1] : 0) ^ times(divider[j], f);
        }
    }

    /* the frame */
    for (int i = 0; i < CODE_SIZE; i++) {
        put(i, 6, !(i & 1));
        put(6, i, !(i & 1));
    }
    rings(3, 3, 4);
    rings(CODE_SIZE - 4, 3, 4);
    rings(3, CODE_SIZE - 4, 4);
    rings(22, 22, 2);
    for (int i = 0; i < 15; i++) { /* which kind of code this is, twice */
        int b = 0x77C4 >> i & 1;
        put(i < 8 ? 8 : i == 8 ? 7 : 14 - i, i < 6 ? i : i < 8 ? i + 1 : 8, b);
        put(i < 8 ? CODE_SIZE - 1 - i : 8, i < 8 ? 8 : CODE_SIZE - 15 + i, b);
    }
    put(8, CODE_SIZE - 8, 1);

    /* the text: up and down in strips of two, from the right */
    int bit = 0;
    for (int right = CODE_SIZE - 1; right > 0; right -= 2) {
        right -= right == 6;
        for (int i = 0; i < 2 * CODE_SIZE; i++) {
            int x = right - (i & 1), y = (right + 1) & 2 ? i / 2 : CODE_SIZE - 1 - i / 2;
            if (!is_frame(x, y)) {
                int b = bit < 8 * (WORDS + CHECKS) ? words[bit / 8] >> (7 - bit % 8) & 1 : 0;
                put(x, y, b ^ !((x + y) & 1));
                bit++;
            }
        }
    }
}

SMALL_CODE_END

/* Torch. */
#include "apps/torch.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"

SMALL_CODE_BEGIN

int torch;

void draw_torch(void) {
    static const u32 L[3] = {WHITE, C(255, 180, 90), C(255, 0, 0)};
    for (int y = YA; y <= YB; y++) {
        if (CL[y] <= CR[y]) {
            fill(CL[y], CR[y], y, L[torch]);
        }
    }
    if (T < 2) {
        text(&F14, 120, 125, MID, "Tap to change", C(60, 60, 60));
    }
}

SMALL_CODE_END

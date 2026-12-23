#pragma once

#include "common.h"

/* Settings: change these first!. */

#define C(r, g, b) (((u32)(r) << 16) | ((g) << 8) | (b)) /* red, green, blue: 0-255 */
#define WHITE      C(255, 255, 255)
#define GREY       C(150, 150, 155)
#define DARK       C(38, 38, 42)
#define ORANGE     C(255, 120, 30)
#define PINK       C(255, 60, 95)
#define LIME       C(200, 245, 50)
#define SKY        C(55, 195, 255)
#define GREEN      C(50, 210, 90)
#define RED        C(255, 70, 60)
#define PURPLE     C(180, 110, 255)
#define ROSE       C(255, 85, 185)
#define YELLOW     C(255, 195, 45)

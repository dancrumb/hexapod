#include <math.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#include "joints.h"

/*
 * Calculates the knee and ankle angles for a given location in the plain of the leg
 * Defaults to shin pointing "down" to avoid ambiguity
 */
float *joints(float x, float y)
{
    float *coords = malloc(2 * sizeof(x));
    hard_assert(coords != NULL);

    float cos_ank = (pow(x, 2) + pow(y, 2)) / B - A;
    float cos2_ank = cos_ank * cos_ank;
    float sin_ank = -sqrt(1 - cos2_ank);

    coords[1] = atan2f(sin_ank, cos_ank);
    coords[0] = atan2f(y, x) - atan2f(SHIN * sin_ank, THIGH + SHIN * cos_ank);

    return coords;
}
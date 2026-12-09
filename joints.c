#include <math.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#include "joints.h"

/*
 * Calculates the knee and ankle angles for a given location in the plain of the leg
 * Defaults to shin pointing "down" to avoid ambiguity
 */
JointAngles *joints(float x, float y)
{
    JointAngles *angles = malloc(sizeof(JointAngles));
    hard_assert(angles != NULL);

    float cos_ank = (pow(x, 2) + pow(y, 2)) / B - A;
    float cos2_ank = cos_ank * cos_ank;
    float sin_ank = -sqrt(1 - cos2_ank);

    angles->knee = atan2f(y, x) - atan2f(SHIN * sin_ank, THIGH + SHIN * cos_ank);
    angles->ankle = atan2f(sin_ank, cos_ank);

    return angles;
}
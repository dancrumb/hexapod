#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#include "joints.h"

/*
 * The servos turn ±90°. The extra allows for float rounding: π/2 worked out
 * in float can come out a hair over M_PI_2.
 */
#define SERVO_ANGLE_LIMIT (M_PI_2 + 1e-6)

/*
 * Works out the knee and ankle angles for one of the two ways the leg can
 * bend to reach (x, y), given the cosine and sine of the ankle angle.
 * sin_ank <= 0 bends the shin down; sin_ank >= 0 bends it up.
 */
static JointAngles solve(float x, float y, double cos_ank, double sin_ank)
{
    float knee = atan2f(y, x) - atan2f(SHIN * sin_ank, THIGH + SHIN * cos_ank);

    return (JointAngles){
        // Keep the knee in -π..π, so it can be compared with the servo's range.
        .knee = remainder(knee, 2.0 * M_PI),
        .ankle = atan2(sin_ank, cos_ank),
    };
}

static bool withinServoRange(JointAngles angles)
{
    return (fabs(angles.knee) <= SERVO_ANGLE_LIMIT) && (fabs(angles.ankle) <= SERVO_ANGLE_LIMIT);
}

/*
 * Calculates the knee and ankle angles for a given location in the plane of the leg.
 *
 * Most points can be reached two ways: with the shin bent down from the
 * thigh, or bent up. This prefers the shin bent down, but bends it up if
 * only that keeps both joints within the servos' ±90°. If neither does, it
 * returns the shin-down angles, which mapAngleToPulseWidth() will reject.
 */
JointAngles *joints(float x, float y)
{
    JointAngles *angles = malloc(sizeof(JointAngles));
    hard_assert(angles != NULL);

    double cos_ank = (pow(x, 2) + pow(y, 2)) / B - A;
    double cos2_ank = cos_ank * cos_ank;
    double sin_ank = sqrt(1 - cos2_ank);

    JointAngles shinDown = solve(x, y, cos_ank, -sin_ank);
    JointAngles shinUp = solve(x, y, cos_ank, sin_ank);

    *angles = (withinServoRange(shinDown) || !withinServoRange(shinUp)) ? shinDown : shinUp;

    return angles;
}

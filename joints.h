#ifndef JOINTS_H
#define JOINTS_H

#define THIGH 100
#define SHIN 100

#define B (2 * THIGH * SHIN)
// Divide as double: with integer lengths, integer division would truncate
// this whenever THIGH and SHIN differ.
#define A ((THIGH * THIGH + SHIN * SHIN) / (double)B)

typedef struct JointAngles
{
    double knee;
    double ankle;
} JointAngles;

JointAngles *joints(float x, float y);

#endif
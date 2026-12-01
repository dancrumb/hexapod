#ifndef JOINTS_H
#define JOINTS_H

#define THIGH 100
#define SHIN 100

#define B (2 * THIGH * SHIN)
#define A ((THIGH * THIGH + SHIN * SHIN) / B)

float *joints(float x, float y);

#endif
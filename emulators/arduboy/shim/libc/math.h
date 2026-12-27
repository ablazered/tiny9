#ifndef MINI_MATH_H
#define MINI_MATH_H
#ifdef __cplusplus
extern "C" {
#endif
double sin(double); double cos(double); double tan(double); double atan2(double, double); double atan(double);
double sqrt(double); double fabs(double); double floor(double); double ceil(double); double fmod(double, double); double pow(double, double);
float sinf(float); float cosf(float); float sqrtf(float); float fabsf(float); float floorf(float); float ceilf(float); float atan2f(float, float);
double log(double); double exp(double);
#define M_PI 3.14159265358979323846
#ifdef __cplusplus
}
#endif
#endif

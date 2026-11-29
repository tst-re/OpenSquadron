/**
 * @file math_trig.c
 * @brief Domain-clamped trig helpers: arcsine (polynomial approximation),
 *        arccosine (pi/2 - asin), and a quadrant-resolved atan2.
 *
 * The arcsine is a custom polynomial approximation, not the C library asin;
 * its coefficients and evaluation order are significant for reproducibility.
 */

#include <math.h>

#include "math/constants.h"
#include "math/trig.h"

double __stdcall math_Asin_568020(const float x) {
    double result = x;
    char useDirect;

    if (x > 0.99999899f) {
        return MATH_HALF_PI;
    }
    if (result < -0.99999899) {
        return -MATH_HALF_PI;
    }
    if (result >= 0.70710677 || result <= -0.70710677) {
        useDirect = 0;
        /* Range-reduced value takes the sign of the input. */
        const char negate = (result < 0.0);
        result = sqrt(1.0 - result * result);
        if (negate) {
            result = -result;
        }
    } else {
        useDirect = 1;
    }
    if (result >= 0.001 || result <= -0.001) {
        /* Odd-power series: result + c1*r^9 + c2*r^7 + c3*r^5 + c4*r^3. */
        result = result
               + result * result * result * (result * result) * (result * result) * (result * result) * 0.047446001
               + result * result * result * (result * result) * (result * result) * 0.044642858
               + result * result * result * (result * result) * 0.075000003
               + result * result * result * 0.16666667;
    }
    if (!useDirect) {
        if (x >= 0.0f) {
            return MATH_HALF_PI - result;
        } else {
            return -MATH_HALF_PI - result;
        }
    }
    return result;
}

double __stdcall math_Acos_568110(const float x) {
    return MATH_HALF_PI - math_Asin_568020(x);
}

double __stdcall math_Atan2_568130(const float x, const float y) {
    const long double lenSq = x * x + y * y;
    if (lenSq <= 0.0) {
        return 0.0;
    }
    const long double len = sqrt((double)lenSq);
    const float ny = (float)(y / len);
    const float nx = (float)(x / len);
    if (fabsf(ny) <= fabsf(nx)) {
        if (nx < 0.0f) {
            if (ny < 0.0f) {
                return MATH_THREE_HALF_PI - math_Asin_568020(-ny);
            } else {
                return math_Asin_568020(ny) + MATH_THREE_HALF_PI;
            }
        } else if (ny < 0.0f) {
            return math_Asin_568020(-ny) + MATH_HALF_PI;
        } else {
            return MATH_HALF_PI - math_Asin_568020(ny);
        }
    } else if (nx < 0.0f) {
        if (ny < 0.0f) {
            return math_Asin_568020(-nx) + MATH_PI;
        } else {
            return MATH_TWO_PI - math_Asin_568020(-nx);
        }
    } else if (ny < 0.0f) {
        return MATH_PI - math_Asin_568020(nx);
    } else {
        return math_Asin_568020(nx);
    }
}

void __cdecl math_SinCosDeg_477E5A(float angleDeg, float *outSin, float *outCos) {
    const long double radians = angleDeg * MATH_DEG2RAD;
    *outCos = (float)cos((double)radians);
    *outSin = (float)sin((float)radians);
}

float __cdecl math_LerpAngleDeg_477F7C(float a, float b, float t) {
    float result;
    if ((a < 0.0f || b < 0.0f) && (a > 0.0f || b > 0.0f)) {
        /* Opposite signs: choose the shorter arc around the +/-180 wrap. */
        const double sum = fabs(a) + fabs(b);   /* compared unrounded, stored as float */
        const float total = (float)sum;
        float step;
        if (sum >= 180.0) {
            step = (float)((360.0 - total) * t);
        } else {
            step = (float)(total * t);
        }
        if (a <= 0.0f) {
            result = (total > 180.0f) ? a - step : a + step;
        } else {
            result = (total > 180.0f) ? a + step : a - step;
        }
    } else {
        const float aa = (float)(a + 180.0);
        result = (float)((b + 180.0 - aa) * t + aa - 180.0);
    }
    /* The binary calls fmod(result, 180.0) here and discards the value; it has
     * no effect on the returned result. */
    (void)fmod((double)result, 180.0);
    return result;
}

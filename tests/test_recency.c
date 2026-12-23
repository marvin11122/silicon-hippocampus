#include "silicon_hc.h"

#include <math.h>
#include <stdio.h>

int main(void) {
    uint64_t now = 1700000000ULL;
    float fresh = shc_recency_bonus(now, now);
    float one_sec = shc_recency_bonus(now - 1, now);
    float one_day = shc_recency_bonus(now - 86400ULL, now);
    if (!(fresh > 0.09f && fresh < 0.11f)) {
        printf("FAIL fresh %.6f\n", fresh);
        return 1;
    }
    if (!isfinite(one_sec) || !(one_sec > 0.09f && one_sec < 0.11f)) {
        printf("FAIL one second %.6f\n", one_sec);
        return 1;
    }
    if (!isfinite(one_day) || !(one_day > 0.03f && one_day < 0.04f)) {
        printf("FAIL one day %.6f\n", one_day);
        return 1;
    }
    printf("recency checks passed\n");
    return 0;
}

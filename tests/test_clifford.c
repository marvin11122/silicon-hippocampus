#include "clifford.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int fails;

static void expect_near(const char *name, float got, float want) {
    if (fabsf(got - want) > 1e-5f) {
        printf("FAIL %s got %.8f want %.8f\n", name, got, want);
        fails++;
    }
}

static multivector_t basis_e1(void) {
    multivector_t v;
    memset(&v, 0, sizeof(v));
    v.e1 = 1.0f;
    return v;
}

int main(void) {
    multivector_t e1 = basis_e1();
    multivector_t e2;
    multivector_t prod;
    memset(&e2, 0, sizeof(e2));
    e2.e2 = 1.0f;

    clifford_geometric_product(&e1, &e1, &prod);
    expect_near("e1*e1 scalar", prod.s, 1.0f);
    expect_near("e1*e1 e1", prod.e1, 0.0f);
    expect_near("e1*e1 e12", prod.e12, 0.0f);

    clifford_geometric_product(&e1, &e2, &prod);
    expect_near("e1*e2 scalar", prod.s, 0.0f);
    expect_near("e1*e2 e12", prod.e12, 1.0f);

    expect_near("similarity e1,e1", clifford_similarity(&e1, &e1), 1.0f);
    expect_near("similarity e1,e2", clifford_similarity(&e1, &e2), 0.0f);

    multivector_t rotated = e1;
    const float half_turn = acosf(-1.0f);
    clifford_rotate(&rotated, half_turn / 2.0f, 0);
    expect_near("rotor90 e12 plane scalar", rotated.s, 0.0f);
    expect_near("rotor90 e12 plane e1", rotated.e1, 0.0f);
    expect_near("rotor90 e12 plane e2", rotated.e2, 1.0f);

    if (fails) {
        printf("%d clifford checks failed\n", fails);
        return 1;
    }
    printf("clifford checks passed\n");
    return 0;
}

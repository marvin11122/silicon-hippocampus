#include "clifford.h"

#include <math.h>

void clifford_geometric_product(const multivector_t *a, const multivector_t *b, multivector_t *c) {
    c->s    = a->s*b->s + a->e1*b->e1 + a->e2*b->e2 + a->e3*b->e3 - a->e12*b->e12 - a->e23*b->e23 - a->e31*b->e31 - a->e123*b->e123;
    c->e1   = a->s*b->e1 + a->e1*b->s - a->e2*b->e12 + a->e3*b->e31 + a->e12*b->e2 - a->e23*b->e123 - a->e31*b->e3 - a->e123*b->e23;
    c->e2   = a->s*b->e2 + a->e1*b->e12 + a->e2*b->s - a->e3*b->e23 - a->e12*b->e1 + a->e23*b->e3 - a->e31*b->e123 - a->e123*b->e31;
    c->e3   = a->s*b->e3 - a->e1*b->e31 + a->e2*b->e23 + a->e3*b->s - a->e12*b->e123 - a->e23*b->e2 + a->e31*b->e1 - a->e123*b->e12;
    c->e12  = a->s*b->e12 + a->e1*b->e2 - a->e2*b->e1 + a->e3*b->e123 + a->e12*b->s - a->e23*b->e31 + a->e31*b->e23 + a->e123*b->e3;
    c->e23  = a->s*b->e23 + a->e1*b->e123 + a->e2*b->e3 - a->e3*b->e2 + a->e12*b->e31 + a->e23*b->s - a->e31*b->e12 + a->e123*b->e1;
    c->e31  = a->s*b->e31 - a->e1*b->e3 + a->e2*b->e123 + a->e3*b->e1 - a->e12*b->e23 + a->e23*b->e12 + a->e31*b->s + a->e123*b->e2;
    c->e123 = a->s*b->e123 + a->e1*b->e23 + a->e2*b->e31 + a->e3*b->e12 + a->e12*b->e3 + a->e23*b->e1 + a->e31*b->e2 + a->e123*b->s;
}

void clifford_reverse(const multivector_t *a, multivector_t *ar) {
    ar->s = a->s;
    ar->e1 = a->e1; ar->e2 = a->e2; ar->e3 = a->e3;
    ar->e12 = -a->e12; ar->e23 = -a->e23; ar->e31 = -a->e31;
    ar->e123 = -a->e123;
}

float clifford_norm(const multivector_t *a) {
    multivector_t ar, prod;
    clifford_reverse(a, &ar);
    clifford_geometric_product(a, &ar, &prod);
    return sqrtf(fabsf(prod.s));
}

void clifford_normalize(multivector_t *a) {
    float n = clifford_norm(a);
    if (n < 1e-8f) return;
    a->s /= n; a->e1 /= n; a->e2 /= n; a->e3 /= n;
    a->e12 /= n; a->e23 /= n; a->e31 /= n; a->e123 /= n;
}

void clifford_rotate(multivector_t *mv, float angle, int plane) {
    multivector_t r, r_rev, temp, result;
    float half = angle * 0.5f;
    float c = cosf(half), s = sinf(half);

    r.s = c; r.e1 = 0; r.e2 = 0; r.e3 = 0;
    /* Positive angle takes e1 toward e2 in plane 0 (e12). */
    r.e12 = (plane == 0) ? -s : 0;
    r.e23 = (plane == 1) ? -s : 0;
    r.e31 = (plane == 2) ? -s : 0;
    r.e123 = 0;
    clifford_normalize(&r);

    clifford_reverse(&r, &r_rev);
    clifford_geometric_product(&r, mv, &temp);
    clifford_geometric_product(&temp, &r_rev, &result);
    *mv = result;
}

float clifford_similarity(const multivector_t *a, const multivector_t *b) {
    multivector_t ar, prod;
    clifford_reverse(a, &ar);
    clifford_geometric_product(&ar, b, &prod);
    return prod.s;
}

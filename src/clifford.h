#ifndef CLIFFORD_H
#define CLIFFORD_H

/* 3D geometric algebra, 8 components. No GPU and no model. */

typedef struct {
    float s;
    float e1, e2, e3;
    float e12, e23, e31;
    float e123;
} multivector_t;

void clifford_geometric_product(const multivector_t *a, const multivector_t *b, multivector_t *c);
void clifford_reverse(const multivector_t *a, multivector_t *ar);
float clifford_norm(const multivector_t *a);
void clifford_normalize(multivector_t *a);
void clifford_rotate(multivector_t *mv, float angle, int plane);
float clifford_similarity(const multivector_t *a, const multivector_t *b);

#endif

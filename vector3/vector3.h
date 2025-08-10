#pragma once
#include <raylib.h>

// Add Vector b to Vector a
void Vector3Add(Vector3* a, Vector3 b);

// Subtract Vector b from Vector a
void Vector3Sub(Vector3* a, Vector3 b);

// Multiply Vector a by value
void Vector3Mul(Vector3* a, float value);

// Divide Vector a by value
void Vector3Div(Vector3* a, float value);

// Calculate magnitude squared of a vector
float Vector3MagSq(Vector3 v);



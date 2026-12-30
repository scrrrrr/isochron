// isochron – list of division values
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// Each step says how many steps an output makes per crotchet (beat),
// as a fraction numerator/denominator. ×4 = 4 steps per crotchet (semiquavers),
// ÷2 = one step every two crotchets (minims).
// The list runs from fast to slow; the default is ×1.
// 53 steps, with triplets, dotted values and odd divisors for polymetre.
#pragma once
#include <stdint.h>

namespace tt {

struct Division {
  uint16_t steps;  // numerator: steps ...
  uint16_t beats;  // denominator: ... per this many crotchets
  const char* label;
};

static constexpr Division kDivisions[] = {
    // Faster than a crotchet
    {192, 1, "×192"}, {96, 1, "×96"}, {64, 1, "×64"}, {48, 1, "×48"},
    {32, 1, "×32"},   {24, 1, "×24"}, {16, 1, "×16"}, {12, 1, "×12"},
    {8, 1, "×8"},     {7, 1, "×7"},   {6, 1, "×6"},   {5, 1, "×5"},
    {4, 1, "×4"},     {3, 1, "×3"},   {8, 3, "×8/3"},  // dotted semiquaver
    {2, 1, "×2"},     {3, 2, "×3/2"},                  // crotchet triplet
    {4, 3, "×4/3"},                                    // dotted quaver
    {1, 1, "×1"},
    // Slower than a crotchet
    {3, 4, "÷4/3"},                                    // minim triplet
    {2, 3, "÷1.5"},                                    // dotted crotchet
    {1, 2, "÷2"},     {3, 8, "÷8/3"},                  // semibreve triplet
    {1, 3, "÷3"},     {1, 4, "÷4"},   {1, 5, "÷5"},   {1, 6, "÷6"},
    {1, 7, "÷7"},     {1, 8, "÷8"},   {1, 9, "÷9"},   {1, 10, "÷10"},
    {1, 11, "÷11"},   {1, 12, "÷12"}, {1, 13, "÷13"}, {1, 14, "÷14"},
    {1, 15, "÷15"},   {1, 16, "÷16"}, {1, 24, "÷24"}, {1, 32, "÷32"},
    {1, 48, "÷48"},   {1, 64, "÷64"}, {1, 96, "÷96"}, {1, 128, "÷128"},
    {1, 192, "÷192"}, {1, 256, "÷256"}, {1, 384, "÷384"}, {1, 512, "÷512"},
    {1, 768, "÷768"}, {1, 1024, "÷1024"}, {1, 2048, "÷2048"}, {1, 4096, "÷4096"},
    {1, 8192, "÷8192"}, {1, 16384, "÷16384"},
};

static constexpr int kNumDivisionSteps = sizeof(kDivisions) / sizeof(kDivisions[0]);
static constexpr int kDefaultDivision  = 18;  // ×1

static_assert(kNumDivisionSteps == 53, "Division list was fixed at 53 steps");

// Index of the division with this label (as shown, e.g. "×4"); kDefaultDivision if none.
inline int DivisionIndex(const char *label) {
  for (int i = 0; i < kNumDivisionSteps; ++i) {
    const char *a = kDivisions[i].label, *b = label;
    while (*a && *a == *b) ++a, ++b;
    if (*a == 0 && *b == 0) return i;
  }
  return kDefaultDivision;
}

}  // namespace tt

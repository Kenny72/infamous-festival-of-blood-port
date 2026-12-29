/* (fob) From inFAMOUS 2's port (natives/main/small_leaves.cpp, v0.7.0, MIT, Copyright (c) Sami Enazi and contributors):
 * the same code in Festival of Blood, at this game's addresses: the functions found here for certain. */
/* A second batch of small, hot main-thread functions of the game, written as PC code (main_thread.cpp lists them
 * with their addresses; small_leaves.h names them):
 *   math       a fast log10, a node matrix's inverse, curve and table lookups, a matrix's longest axis, the closest
 *              point of a segment or a line, the float library's scaled exp, a matrix product, an analog stick's
 *              step, a time-range table, a job array's size, a sort comparison, two matrices "the same within a
 *              tolerance";
 *   entities   a HUD widget's alpha, the light transforms an entity hands its lights, two float getters, an
 *              actor's world matrix, an entity's tint, an anim object's bone matrix, an effect's matrix, a light's
 *              distance bands, the current viewport as fractions of the screen;
 *   trees      a box against a tree of planes (the visibility culling's), a point against a 2D tree of lines
 *              (which leaf: the collision's), the items of a tree of boxes that overlap a box.
 *
 * Same output, not the same bytes: rounding may differ in the last bits (the PS3 fuses multiply-adds; a v2 build
 * without FMA3 rounds twice), but every branch, every compare (NaN = unordered, as fcmpu and vcmp), every integer,
 * every word written (and its order where the game could read it back) and every call into the game (same
 * arguments, the original frame size and return address, lr as it came) is the original's. Where the PS3's
 * vector unit flushes tiny numbers to zero (non-Java mode) and that can change a decision, it is done here too.
 * The game's calls that the engine hooks (the frame allocator's push and pop, GCM) are called, never written
 * here. A bool function may leave a rare case to the game's own version (false: it has changed nothing). */
#include <stdio.h>

#include "small_leaves.h"
#include "math3d.h"
#include "nan_check.h"

/* PS3_PC_MAIN2_NANCHECK (nan_check.h): every float this file writes or returns is looked at (group 9, PS3_PC_LEAVES2).
 * vmaxfp / vminfp copies are ps3Max / ps3Min (the PS3's NaN). Elsewhere the NaN's bits are left as SSE makes them
 * where nobody reads them as bits: each function says so in one line. */
enum { kGroup = 9 };

/* ================================================================================================================
 * math (helpers in slm)
 * ================================================================================================================ */
namespace game {
namespace slm {

/* ---- scalars ---- */
PC_INLINE float argFloat(const ppu_context* c, int f) { return (float)c->fpr[f]; }       /* as stfs leaves it */
PC_INLINE void returnFloat(ppu_context* c, float f) { c->fpr[1] = (double)f; }
PC_INLINE uint32_t bitsOf(float f) { uint32_t v; memcpy(&v, &f, 4); return v; }
PC_INLINE float fromBits(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
/* a*b + c rounded once (the PS3's fmadds). Without FMA3 in double: the product of two floats is exact there, so only
 * the sum rounds twice (a last-bit difference in rare halfway cases); the exp's x - n ln 2 needs this precision */
PC_INLINE float fmadd(float a, float b, float c)
{
#if defined(__FMA__)
    return _mm_cvtss_f32(_mm_fmadd_ss(_mm_set_ss(a), _mm_set_ss(b), _mm_set_ss(c)));
#else
    return (float)((double)a * (double)b + (double)c);
#endif
}
/* fctiwz: toward zero, saturating; NaN -> INT_MIN */
PC_INLINE int32_t toIntTruncated(float x)
{
    if (!(x < 2147483648.0f)) return x != x ? INT32_MIN : INT32_MAX;
    return _mm_cvttss_si32(_mm_set_ss(x));                      /* below -2^31: INT_MIN, as fctiwz */
}
/* fctidz: toward zero, saturating; NaN -> INT64_MIN */
PC_INLINE int64_t toInt64Truncated(double x)
{
    if (!(x < 9223372036854775808.0)) return x != x ? INT64_MIN : INT64_MAX;
    return _mm_cvttsd_si64(_mm_set_sd(x));                      /* below -2^63: INT64_MIN, as fctidz */
}

/* ---- vectors ---- */
static const float kFltMin = 1.17549435e-38f;                   /* the smallest normal float */
/* the squares of v's lanes as the PS3's vector unit gives them: below the smallest normal, 0 (NaN stays) */
PC_INLINE Vec squares(Vec v)
{
    const Vec p = mul(v, v);
    return _mm_andnot_ps(_mm_cmplt_ps(p, splat(kFltMin)), p);
}
PC_INLINE Vec squaredLength3(Vec v)
{
    const Vec p = squares(v);
    return add(add(lane<0>(p), lane<1>(p)), lane<2>(p));
}
/* below the smallest normal: 0 of the same sign (the PS3's vector unit, non-Java mode; NaN stays) */
PC_INLINE Vec flushed(Vec v) { return _mm_andnot_ps(_mm_cmplt_ps(absolute(v), splat(kFltMin)), v); }
/* 1/x and 1/sqrt(x) refined once as the game does, with the vector unit's flushes: for x beyond 2^126 the estimate
 * (or its square) is a denormal, so 1/x is 0 and 1/sqrt(x) comes out 1.5 times too big there, as on the PS3 */
PC_INLINE Vec reciprocalVmx(Vec x)
{
    const Vec e = flushed(_mm_div_ps(one(), x));
    return mulAdd(subMul(one(), e, x), e, e);
}
PC_INLINE Vec inverseSqrtVmx(Vec x)
{
    const Vec e = flushed(_mm_div_ps(one(), _mm_sqrt_ps(x)));
    return mulAdd(subMul(one(), x, flushed(mul(e, e))), mul(e, splat(0.5f)), e);
}
/* the length from a squared length in every lane: the refined 1/sqrt times the square, 0 below the smallest normal */
PC_INLINE Vec lengthOfSquare(Vec s) { return _mm_and_ps(mul(inverseSqrtVmx(s), s), _mm_cmpgt_ps(s, splat(kFltMin))); }
/* a*b + 0, as vmaddfp with a zero addend gives it (a -0 product becomes +0) */
PC_INLINE Vec mulPlus0(Vec a, Vec b) { return mulAdd(a, b, zero()); }

/* ---- 0051F830 / 0051FD30: the point of the segment (clamped) or line a -> b nearest to p ---- */
/* NaN bits: the clamp is the PS3's (ps3Min / ps3Max); the products' NaNs are left as SSE makes them (the callers use
 * the point, fraction and distance as numbers: a NaN there is a fault either way, which the check reports) */
template <bool kClamp>
static void closestPoint(ppu_context* c)
{
    const char* fn = kClamp ? "closest_point_on_segment" : "closest_point_on_line";
    const Vec p = argVec(c, 2), a = argVec(c, 3), d = sub(argVec(c, 4), a);
    const Addr distance = load32((Addr)c->gpr[1] + 0x74);       /* the 9th argument, read before any store */
    const Vec dd = squaredLength3(d);
    Vec t = zero();
    if (first(dd) >= 9.99999975e-05f) {
        t = mulPlus0(reciprocalVmx(dd), dot3(sub(p, a), d));
        if (kClamp) t = ps3Max(ps3Min(t, one()), zero());
    }
    const Vec q = mulAdd(d, t, a);
    if (const Addr fraction = argInt(c, 10)) { storeFloat(fraction, first(t)); nanFloats(kGroup, fn, "fraction along the line", fraction, 1); }
    if (const Addr point = argInt(c, 9)) { storeVec(point, q); nanVecs(kGroup, fn, "closest point", point, 1); }
    if (distance) { storeFloat(distance, first(lengthOfSquare(squaredLength3(sub(q, p))))); nanFloats(kGroup, fn, "distance to the point", distance, 1); }
}

/* ---- 0065854C: Dinkumware's _FDscale (0065DEF8) on a float's bits: times 2^lexp, no rounding below the normal
 * range. code: -1 a number, 0 zero, 1 infinity, 2 NaN. false = a denormal input (the game normalizes it first) ---- */
static bool scaleBits(uint32_t w, int32_t lexp, uint32_t* out, int32_t* code)
{
    const uint32_t xchar = (w >> 23) & 0xFFu, sign = w & 0x80000000u;
    *out = w;
    if (xchar == 0xFFu) { *code = (w & 0x7FFFFFu) ? 2 : 1; return true; }
    if (xchar == 0) { *code = 0; return !(w & 0x7FFFFFu); }
    const int32_t e = (int32_t)xchar + lexp;
    if (lexp > 0xFE || e > 0xFE) { *out = sign | 0x7F800000u; *code = 1; return true; }
    if (e > 0) { *out = (w & 0x807FFFFFu) | ((uint32_t)e << 23); *code = -1; return true; }
    if (e < -22) { *out = sign; *code = 0; return true; }
    *out = sign | (((w & 0x7FFFFFu) | 0x800000u) >> (1 - e));     /* truncated, as the game's shifts */
    *code = -1;
    return true;
}

}   /* namespace slm */


/* ================================================================================================================ */

/* 0060A448 (map: fast_log2_approx) log10 of f1 -> f1, fast: the exponent bits times ln 2 plus 2 atanh((m-1)/(m+1))
 * of the mantissa with the exponent bits OR-ed with 127's (not replaced: as the game), times log10(e). Nothing left. */
void log10_fast(ppu_context* c)
{
    const uint32_t w = slm::bitsOf(slm::argFloat(c, 1));
    const float m = slm::fromBits(w | 0x3F800000u), e = (float)((w >> 23) & 0xFFu);
    const float s = ps3NanPick((m - 1.0f) / (m + 1.0f), m - 1.0f, m + 1.0f, m - 1.0f);   /* inf / inf: the PS3's 0x7FC00000 */
    const float series = slm::fmadd(s, s * (s * 0.333333343f), s);              /* one NaN at most from here on: it passes as is */
    const float r = slm::fmadd(e - 127.0f, 0.693147182f, series + series) * 0.434294492f;
    slm::returnFloat(c, r);
    nanValue(kGroup, "log10_fast", "log10 result", r);                          /* x >= 2 gives NaN on the PS3 too (the OR quirk) */
}

/* 000336EC (map: mat4_inverse_altivec) r3 = out (64 bytes), r4 = an object, r5 = an index: the 3x4 matrix number r5
 * of the table at r4->[0x14]->[0x24] (48 bytes each; its rows are the columns of an affine matrix: axes in x y z,
 * the position in w) -> its inverse as a 4x4 matrix of rows (axes, position; w 0 0 0 1) at r3; r3 returned (32 bits).
 * A zero (or tiny: the vector unit flushes it) determinant gives NaN as in the game. All input is read before the
 * output is written. Nothing left. */
void matrix_inverse_from_columns(ppu_context* c)
{
    const Addr out = argInt(c, 3);
    const Addr src = load32(load32(argInt(c, 4) + 0x14) + 0x24) + argInt(c, 5) * 48u;
    Vec X = loadVec(src), Y = loadVec(src + 16), Z = loadVec(src + 32), T = _mm_setr_ps(0, 0, 0, 1);
    _MM_TRANSPOSE4_PS(X, Y, Z, T);                              /* columns: axes (w 0) and position (w 1) */
    const Vec c12 = cross(Y, Z), c20 = cross(Z, X), c01 = cross(X, Y);
    const Vec p = slm::mulPlus0(c01, Z);
    const Vec det = slm::flushed(add(add(lane<0>(p), lane<1>(p)), lane<2>(p)));   /* a tiny one is 0 */
    const Vec r = w0(slm::reciprocalVmx(det));
    Vec R0 = c12, R1 = c20, R2 = c01, R3 = zero();
    _MM_TRANSPOSE4_PS(R0, R1, R2, R3);                          /* the adjugate's rows, w 0 */
    const Vec nT = negate(T);
    const Vec moved = mulAdd(R2, lane<2>(nT), mulAdd(R1, lane<1>(nT), slm::mulPlus0(R0, lane<0>(nT))));
    const Mat4 inv = {slm::mulPlus0(R0, r), slm::mulPlus0(R1, r), slm::mulPlus0(R2, r), add(slm::mulPlus0(moved, r), _mm_setr_ps(0, 0, 0, 1))};
    storeMat4(out, inv);
    nanVecs(kGroup, "matrix_inverse_from_columns", "inverse matrix", out, 4);
    c->gpr[3] = out;
}
/* NaN bits (matrix_inverse_from_columns): a singular or NaN matrix gives NaN rows either way; the game uses them as
 * numbers (products, never compared as integers), so the payload SSE picks is left */

/* 005B3BFC (map: sample_curve_linear) r3 = a table {floats*, ?, start, ?, scale}: at i = (f1 - start) * scale the
 * table's two floats [i] and [i+1] mixed by the fraction -> f1. The index is the 64-bit truncation; the address and
 * the fraction use its low 32 bits (as the game: a negative index reads before the table). Nothing left. */
void curve_table_sample(ppu_context* c)
{
    const Addr curve = argInt(c, 3);
    const float at = (slm::argFloat(c, 1) - loadFloat(curve + 8)) * loadFloat(curve + 0x10);
    const uint32_t i = (uint32_t)slm::toInt64Truncated(at);
    const Addr entry = load32(curve) + (i << 2);
    const float a = loadFloat(entry), b = loadFloat(entry + 4);
    const float r = slm::fmadd(at - (float)i, b - a, a);
    slm::returnFloat(c, r);
    nanValue(kGroup, "curve_table_sample", "curve value", r);                  /* NaN bits: f1 is used as a number */
}

/* 00524B80 (map: curve_linear_eval) r3 = {x0, x1, y0, y1}: t = (f1 - x0) / (x1 - x0) clamped to 0..1 (NaN -> 0,
 * as the game's fsel) -> f1 = y0 + t (y1 - y0). Nothing left. */
void remap_clamped(ppu_context* c)
{
    const Addr r = argInt(c, 3);
    const float x0 = loadFloat(r), y0 = loadFloat(r + 8);
    const float t = (slm::argFloat(c, 1) - x0) / (loadFloat(r + 4) - x0);
    const float upper = t - 1.0f >= 0.0f ? 1.0f : t;
    const float clamped = upper >= 0.0f ? upper : 0.0f;
    const float v = slm::fmadd(clamped, loadFloat(r + 12) - y0, y0);
    slm::returnFloat(c, v);
    nanValue(kGroup, "remap_clamped", "remapped value", v);                    /* NaN bits: f1 is used as a number (the fsel above is exact) */
}

/* 0051B044 (map: mat4_square_lengths) the matrix at r3: the longest of its first three rows' x y z lengths -> f1
 * (0 below the smallest normal squared length; NaN if a row is NaN, as vmaxfp). Nothing left. */
void matrix_longest_axis(ppu_context* c)
{
    const Addr m = argInt(c, 3);
    const Vec l = ps3Max(ps3Max(slm::squaredLength3(loadVec(m)), slm::squaredLength3(loadVec(m + 16))), slm::squaredLength3(loadVec(m + 32)));
    const float r = first(slm::lengthOfSquare(l));
    slm::returnFloat(c, r);
    nanValue(kGroup, "matrix_longest_axis", "longest axis length", r);         /* the maxima are the PS3's; the root's NaN is used as a number */
}

/* 0051F830 (map: ray_sphere_intersect_clamped) the point of the segment v3 -> v4 nearest to v2: r10 = the fraction
 * (float, 0..1), r9 = the point (vector), the 9th argument (word at the caller's r1 + 0x74) = the distance; each only
 * if its pointer is not 0. Below 0.0001 of squared length (or NaN) the fraction is 0. Nothing left. */
void closest_point_on_segment(ppu_context* c) { slm::closestPoint<true>(c); }

/* 0051FD30 (map: ray_sphere_intersect_unclamped) the same on the whole line (the fraction not clamped). */
void closest_point_on_line(ppu_context* c) { slm::closestPoint<false>(c); }

/* 0065854C (map: exp_float_alt) Dinkumware's _FExp(float* r3, f1 = y, short r5 = eoff): *r3 = y e^(*r3) scaled by
 * 2^eoff -> r3 = -1 a number, 0 zero (also *r3 < -229: 0, and f1 = 0), 1 infinity (*r3 > 229: +inf), 2 NaN. The
 * game's own scaling (0065DEF8) is done here. Left to the game: a result that is a denormal before the scaling
 * (the game normalizes it in 00634A20). */
bool float_exp_scaled(ppu_context* c)
{
    const Addr px = argInt(c, 3);
    const float x = loadFloat(px);
    const double y = c->fpr[1];
    /* the library's announced results (code 1 infinity, 2 NaN) are what its callers test for; a NaN or infinity with
     * code -1 or 0 would be ours: that is checked. NaN bits: the callers read the code, not the payload. */
    if (x < -229.0f) { c->fpr[1] = 0.0; storeFloat(px, 0.0f); returnInt(c, 0); return true; }
    if (y == 0.0) { storeFloat(px, (float)y); nanFloats(kGroup, "float_exp_scaled", "exp result", px, 1); returnInt(c, 0); return true; }
    if (x > 229.0f) { store32(px, 0x7F800000u); returnInt(c, 1); return true; }
    const float scaled = x * 1.44269502f;
    const int16_t n = (int16_t)slm::toIntTruncated((scaled < 0.0f ? -0.5f : 0.5f) + scaled);   /* the low halfword */
    const float g = slm::fmadd((float)n, -1.17304637e-07f, slm::fmadd((float)n, -0.693147063f, x));  /* x - n ln 2 */
    const float eps = 2.98023224e-08f;
    float v;
    if (-eps < g && g < eps) v = (float)y;
    else {
        const float z = g * g, odd = g * slm::fmadd(z, 0.00832082611f, 0.5f), even = z * 0.0999748558f;
        v = (float)(((double)even + (double)odd + 1.0) / ((double)even - (double)odd + 1.0) * y);
    }
    uint32_t bits;
    int32_t code;
    if (!slm::scaleBits(slm::bitsOf(v), (int32_t)n + (int16_t)(uint16_t)c->gpr[5], &bits, &code)) return false;
    store32(px, bits);
    if (code <= 0) nanFloats(kGroup, "float_exp_scaled", "exp result", px, 1);
    returnInt(c, (int16_t)code);
    return true;
}

/* 006AB288 (map: mat4x4_transform_vec4_altivec) r3 = r4 * r5: each row of r4 (its x y z; w unused) through r5's
 * axes, r5's position added to the last row -> r3 (64 bytes); r3 returned (32 bits). All input is read before the
 * output is written (r3 may be r4 or r5). Nothing left. */
void matrix_multiply(ppu_context* c)
{
    const Addr out = argInt(c, 3);
    const Mat4 a = loadMat4(argInt(c, 4)), b = loadMat4(argInt(c, 5));
    auto row = [&](Vec v) { return mulAdd(b.z, lane<2>(v), mulAdd(b.y, lane<1>(v), slm::mulPlus0(b.x, lane<0>(v)))); };
    const Mat4 m = {row(a.x), row(a.y), row(a.z), add(row(a.pos), b.pos)};
    storeMat4(out, m);
    nanVecs(kGroup, "matrix_multiply", "product matrix", out, 4);              /* NaN bits: the rows are used as numbers */
    c->gpr[3] = out;
}

/* 005818A8 (map: job_array_get_size_kb) r3 -> {array}: (the words at array + 0x14 and + 0x18 + 0x3FF) / 1024, of
 * the 32-bit sum (rldicl keeps 22 bits) -> r3. Nothing left. */
void job_array_size_kb(ppu_context* c)
{
    const Addr array = load32(argInt(c, 3));
    c->gpr[3] = (load32(array + 0x14) + 0x3FFu + load32(array + 0x18)) >> 10;
}

}   /* namespace game */

/* ================================================================================================================
 * trees (helpers in slc)
 * ================================================================================================================ */
namespace game {
namespace slc {

/* ---- the vector unit's way with tiny numbers (VMX non-Java mode): a denormal input counts as 0 and a denormal
 * result becomes 0 (each keeps its sign). Applied to what feeds a decision, so every compare is the PS3's. ---- */
static const float kFltMin = 1.17549435e-38f;
PC_INLINE Vec ftz(Vec v)
{
    const Vec tiny = _mm_cmplt_ps(absolute(v), splat(kFltMin));                 /* false for NaN */
    return _mm_andnot_ps(_mm_and_ps(tiny, _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF))), v);
}
PC_INLINE Vec vload(Addr a) { return ftz(loadVec(a)); }                         /* lvx, as the vector unit reads it */
PC_INLINE Vec vadd(Vec a, Vec b) { return ftz(add(a, b)); }
PC_INLINE Vec vsub(Vec a, Vec b) { return ftz(sub(a, b)); }
PC_INLINE Vec vmul(Vec a, Vec b) { return ftz(mul(a, b)); }                     /* vmaddfp a, b, +0 */
PC_INLINE Vec vmadd(Vec a, Vec b, Vec c) { return ftz(mulAdd(a, b, c)); }
/* vmaxfp / vminfp: the PS3's (nan_check.h). The trees and matrices_close only decide on their results (they write no
 * float: their outputs are 1 / 0, leaf numbers and item pointers, nothing to check) */
PC_INLINE Vec maxNaN(Vec a, Vec b) { return ps3Max(a, b); }
PC_INLINE Vec minNaN(Vec a, Vec b) { return ps3Min(a, b); }
/* vcmpgtfp. ... all lanes x y z */
PC_INLINE bool allGreaterXYZ(Vec a, Vec b) { return (_mm_movemask_ps(_mm_cmpgt_ps(a, b)) & 7) == 7; }
/* a.x + a.y + a.z in lane 0 and b.x + b.y + b.z in lane 1, added in the game's order ((x + y) + z) */
PC_INLINE Vec sumsXYZ(Vec a, Vec b)
{
    const Vec xy = _mm_unpacklo_ps(a, b), zw = _mm_unpackhi_ps(a, b);        /* ax bx ay by / az bz aw bw */
    return vadd(vadd(xy, _mm_movehl_ps(xy, xy)), zw);
}

/* ---- 004B2EC4: a box against a tree of planes. node (32 bytes) = {plane n.xyz d, +0x10 back, +0x14 front}: the
 * links are counts of nodes forward from the node, 0 = a leaf. n . p over the box, its least and its most. ---- */
struct BoxSums { float least, most; };
PC_INLINE BoxSums boxAgainstPlane(Vec plane, Vec lo, Vec hi)
{
    const Vec a = vmul(plane, lo), b = vmul(plane, hi);
    const Vec s = sumsXYZ(minNaN(a, b), maxNaN(a, b));
    const Vec d = vsub(s, lane<3>(plane));                                     /* lane 0: least - d, lane 1: most - d */
    return BoxSums{first(d), first(lane<1>(d))};
}
enum { kPlaneStack = 64 };                                                     /* the game's frame has room for 64 */
/* 1 = some of the box is in a front leaf, 0 = none, -1 = more open branches than the game's stack holds */
static int boxInPlaneTree(Addr tree, Addr box)
{
    const Vec lo = vload(box), hi = vload(box + 16);
    /* the first four nodes along the front links: is the whole box behind one of them? */
    Addr node = tree;
    bool behind = false;
    for (int i = 0; i < 4; i++) {
        const Vec plane = vload(node), a = vmul(plane, lo), b = vmul(plane, hi);
        const Vec most = sumsXYZ(maxNaN(a, b), zero());
        behind |= first(lane<3>(plane)) > first(most);
        node += load32(node + 0x14) << 5;                                      /* the fourth's front link: where the walk starts */
    }
    if (behind) return 0;
    Addr open[kPlaneStack];
    int n = 0;
    for (;;) {
        const BoxSums s = boxAgainstPlane(vload(node), lo, hi);
        if (!(s.least > 0.0f)) {
            const uint32_t back = load32(node + 0x10);
            if (s.most < 0.0f) {                                               /* all behind: the back side only */
                if (back) { node += back << 5; continue; }
                if (!n) return 0;
                node = open[--n];
                continue;
            }
            if (back) {                                                        /* across (or NaN): both sides */
                if (n == kPlaneStack) return -1;
                open[n++] = node + (back << 5);
            }
        }
        const uint32_t front = load32(node + 0x14);
        if (!front) return 1;
        node += front << 5;
    }
}

}   /* namespace slc */

/* ================================================================================================================ */

/* 0051B1BC (map: aabb_overlap_test) are two matrices (r3, r4: four rows) the same within a tolerance: every number of
 * the first three rows within f1, of the fourth within f2 (|difference| < tolerance; NaN = no) -> r3 1 / 0 */
void matrices_close(ppu_context* c)
{
    using namespace slc;
    const Addr a = (Addr)c->gpr[3], b = (Addr)c->gpr[4];
    const Vec rowsTolerance = ftz(splat((float)c->fpr[1])), lastTolerance = ftz(splat((float)c->fpr[2]));
    bool close = true;
    for (uint32_t row = 0; row < 4 && close; row++) {
        const Vec d = absolute(vsub(vload(a + 16 * row), vload(b + 16 * row)));
        const Vec most = maxNaN(maxNaN(maxNaN(lane<0>(d), lane<1>(d)), lane<2>(d)), lane<3>(d));
        close = first(row < 3 ? rowsTolerance : lastTolerance) > first(most);
    }
    returnInt(c, close ? 1 : 0);
}

/* 004B2EC4 (map: frustum_cull_node) is any of the box at r4 (min, max) in the open space of the plane tree at r3?
 * r5 = 0: 1 at once. The box wholly behind one of the first four planes along the front links: 0. Then the walk:
 * wholly in front of a plane -> its front child (a front leaf: 1), wholly behind -> its back child (a back leaf: the
 * next open branch, none left: 0), across -> both (back kept for later). -> r3. More than 64 open branches (the game's
 * own stack would run over its saved registers): left to the game. */
bool box_in_plane_tree(ppu_context* c)
{
    if (!(uint32_t)c->gpr[5]) { returnInt(c, 1); return true; }
    const int r = slc::boxInPlaneTree((Addr)c->gpr[3], (Addr)c->gpr[4]);
    if (r < 0) return false;
    returnInt(c, r);
    return true;
}

}   /* namespace game */

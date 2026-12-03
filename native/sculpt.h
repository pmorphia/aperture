/* Sculpting for Aperture's backend: shapes as signed distance fields (spheres, rounded boxes,
   tapered capsules, lathes, extrusions, tubes; smooth unions, carving, and blends; bends,
   twists, mirrors, and noise), turned into smooth meshes with surface nets, colored per part,
   shaded with ambient occlusion and worn edges, and skinned to bones. Also coherent noise and
   procedural surfaces (tileable color, normal, and roughness textures: stone, wood, metal,
   rust, fabric, leather, skin, scales, bark, bricks, tiles, ground, plaster, marble, sand).

   Included by backend.c after the mesh and texture code, whose static functions it uses;
   nothing here is a Flywheel function. A shape arrives as a flat program of doubles in
   prefix order (an operation, its numbers, then its children), built by aperture.fw's Shape
   class. */

/* --- Noise --------------------------------------------------------------------------------- */
static unsigned sc_hash(int x, int y, int z, unsigned seed) {
    unsigned h = seed * 0x9E3779B1u;
    h ^= (unsigned)x * 0x85EBCA77u;
    h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
    h ^= (unsigned)y * 0xC2B2AE3Du;
    h = (h ^ (h >> 13)) * 0x297A2D39u;
    h ^= (unsigned)z * 0x27D4EB2Fu;
    h = (h ^ (h >> 16)) * 0x85EBCA6Bu;
    return h ^ (h >> 13);
}
static float sc_unit(unsigned h) { /* 0 to 1 */
    return (float)(h & 0xFFFFFF) / (float)0xFFFFFF;
}
static float sc_fade(float t) {
    return t * t * t * (t * (t * 6 - 15) + 10);
}
static float sc_grad3(unsigned h, float x, float y, float z) {
    switch (h % 12) {
    case 0: return x + y;
    case 1: return -x + y;
    case 2: return x - y;
    case 3: return -x - y;
    case 4: return x + z;
    case 5: return -x + z;
    case 6: return x - z;
    case 7: return -x - z;
    case 8: return y + z;
    case 9: return -y + z;
    case 10: return y - z;
    default: return -y - z;
    }
}
/* Gradient noise in 3D, about -1 to 1. A `period` above 0 repeats it every `period` units
   along x and y (for tileable textures). */
static float sc_noise3p(float x, float y, float z, unsigned seed, int period) {
    float fx = floorf(x), fy = floorf(y), fz = floorf(z);
    int ix = (int)fx, iy = (int)fy, iz = (int)fz;
    x -= fx, y -= fy, z -= fz;
    float u = sc_fade(x), v = sc_fade(y), w = sc_fade(z);
    float corner[8];
    for (int c = 0; c < 8; c++) {
        int dx = c & 1, dy = (c >> 1) & 1, dz = (c >> 2) & 1;
        int hx = ix + dx, hy = iy + dy;
        if (period > 0) {
            hx = ((hx % period) + period) % period;
            hy = ((hy % period) + period) % period;
        }
        corner[c] = sc_grad3(sc_hash(hx, hy, iz + dz, seed), x - dx, y - dy, z - dz);
    }
    float x00 = corner[0] + (corner[1] - corner[0]) * u, x10 = corner[2] + (corner[3] - corner[2]) * u;
    float x01 = corner[4] + (corner[5] - corner[4]) * u, x11 = corner[6] + (corner[7] - corner[6]) * u;
    float y0 = x00 + (x10 - x00) * v, y1 = x01 + (x11 - x01) * v;
    return (y0 + (y1 - y0) * w) * 0.9f;
}
static float sc_noise3(float x, float y, float z, unsigned seed) {
    return sc_noise3p(x, y, z, seed, 0);
}
/* Layers of noise, each twice as fine and half as strong: about -1 to 1. */
static float sc_fbm3p(float x, float y, float z, int octaves, unsigned seed, int period) {
    float sum = 0, amplitude = 0.5f, total = 0;
    for (int i = 0; i < octaves; i++) {
        sum += sc_noise3p(x, y, z, seed + (unsigned)i * 131u, period) * amplitude;
        total += amplitude;
        x *= 2, y *= 2, z *= 2;
        if (period > 0)
            period *= 2;
        amplitude *= 0.5f;
    }
    return total > 0 ? sum / total : 0;
}
static float sc_fbm3(float x, float y, float z, int octaves, unsigned seed) {
    return sc_fbm3p(x, y, z, octaves, seed, 0);
}
/* Cellular (Worley) noise: the distance to the nearest of points scattered one per unit cell,
   and to the second nearest, and a random number for the nearest one's cell. `period` repeats
   along x and y as for sc_noise3p. */
static void sc_cells3p(float x, float y, float z, unsigned seed, int period, float jitter,
                       float *f1, float *f2, float *id) {
    float fx = floorf(x), fy = floorf(y), fz = floorf(z);
    int ix = (int)fx, iy = (int)fy, iz = (int)fz;
    float best = 1e9f, second = 1e9f;
    unsigned best_hash = 0;
    for (int dz = -1; dz <= 1; dz++)
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int hx = ix + dx, hy = iy + dy;
                if (period > 0) {
                    hx = ((hx % period) + period) % period;
                    hy = ((hy % period) + period) % period;
                }
                unsigned h = sc_hash(hx, hy, iz + dz, seed);
                float px = (float)dx + 0.5f + (sc_unit(h) - 0.5f) * jitter;
                float py = (float)dy + 0.5f + (sc_unit(h * 0x9E3779B1u + 7) - 0.5f) * jitter;
                float pz = (float)dz + 0.5f + (sc_unit(h * 0x85EBCA77u + 13) - 0.5f) * jitter;
                float ex = px - (x - fx), ey = py - (y - fy), ez = pz - (z - fz);
                float d = sqrtf(ex * ex + ey * ey + ez * ez);
                if (d < best) {
                    second = best;
                    best = d;
                    best_hash = h;
                } else if (d < second)
                    second = d;
            }
    *f1 = best;
    *f2 = second;
    *id = sc_unit(best_hash * 0x27D4EB2Fu + 3);
}

/* --- Shapes -------------------------------------------------------------------------------- */
enum {
    SC_SPHERE = 1, SC_BOX = 2, SC_ELLIPSOID = 3, SC_CAPSULE = 4, SC_TORUS = 5, SC_CYLINDER = 6,
    SC_CONE = 7, SC_EXTRUDE = 8, SC_LATHE = 9, SC_TUBE = 10, SC_EMPTY = 11,
    SC_UNION = 20, SC_SUBTRACT = 21, SC_INTERSECT = 22,
    SC_MOVE = 30, SC_TURN = 31, SC_SCALE = 32, SC_MIRROR = 33, SC_REFLECT = 34, SC_TWIST = 35,
    SC_BEND = 36,
    SC_ROUND = 40, SC_SHELL = 41, SC_DISPLACE = 42,
    SC_PAINT = 50, SC_PATTERN = 51, SC_BONE = 52
};
typedef struct {
    int op;
    int a, b;        /* children, or -1 */
    float p[16];     /* numbers of the operation (a turn keeps its inverse matrix here) */
    const double *points; /* outlines and tubes: `count` points of 2 (outlines) or 4 numbers */
    int count;
    float color[3];  /* a solid's color, 0 to 1 */
    int bone;        /* a solid's bone, or -1 */
} ScNode;
typedef struct {
    ScNode *nodes;
    int count, capacity;
    const double *program;
    long length, at;
    bool failed, has_bones, warps; /* warps: twists and bends, which stretch distances */
    float displaced;               /* how far noise can move the surface, in all */
} Sculpt;

static double sc_next(Sculpt *s) {
    if (s->at >= s->length) {
        s->failed = true;
        return 0;
    }
    return s->program[s->at++];
}
static int sc_parse(Sculpt *s, const float color[3], int bone, int depth);
static int sc_parse(Sculpt *s, const float color[3], int bone, int depth) {
    if (s->failed || depth > 512) {
        s->failed = true;
        return -1;
    }
    if (s->count == s->capacity) {
        s->capacity = s->capacity ? s->capacity * 2 : 64;
        s->nodes = realloc(s->nodes, (size_t)s->capacity * sizeof(ScNode));
    }
    int index = s->count++;
    ScNode n;
    memset(&n, 0, sizeof n);
    n.op = (int)sc_next(s);
    n.a = n.b = -1;
    n.bone = bone;
    memcpy(n.color, color, sizeof n.color);
    static const int numbers[64] = {
        [SC_SPHERE] = 1, [SC_BOX] = 4, [SC_ELLIPSOID] = 3, [SC_CAPSULE] = 8, [SC_TORUS] = 2,
        [SC_CYLINDER] = 3, [SC_CONE] = 4, [SC_EXTRUDE] = 2, [SC_LATHE] = 1, [SC_TUBE] = 0,
        [SC_EMPTY] = 0, [SC_UNION] = 1, [SC_SUBTRACT] = 1, [SC_INTERSECT] = 1, [SC_MOVE] = 3,
        [SC_TURN] = 3, [SC_SCALE] = 1, [SC_MIRROR] = 3, [SC_REFLECT] = 3, [SC_TWIST] = 1,
        [SC_BEND] = 1, [SC_ROUND] = 1, [SC_SHELL] = 1, [SC_DISPLACE] = 4, [SC_PAINT] = 3,
        [SC_PATTERN] = 9, [SC_BONE] = 1};
    if (n.op <= 0 || n.op >= 64 || (numbers[n.op] == 0 && n.op != SC_TUBE && n.op != SC_EMPTY)) {
        s->failed = true;
        return -1;
    }
    for (int i = 0; i < numbers[n.op]; i++)
        n.p[i] = (float)sc_next(s);
    if (n.op == SC_EXTRUDE || n.op == SC_LATHE || n.op == SC_TUBE) {
        int width = n.op == SC_TUBE ? 4 : 2;
        n.count = (int)sc_next(s);
        if (n.count < (n.op == SC_TUBE ? 1 : 2) || s->at + (long)n.count * width > s->length) {
            s->failed = true;
            return -1;
        }
        n.points = s->program + s->at;
        s->at += (long)n.count * width;
    }
    if (n.op == SC_TURN) { /* degrees around x, then y, then z, kept as the inverse matrix */
        float a = n.p[0] * (float)M_PI / 180, b = n.p[1] * (float)M_PI / 180,
              c = n.p[2] * (float)M_PI / 180;
        float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), cc = cosf(c), sc = sinf(c);
        /* R = Rz * Ry * Rx, rows of R are columns of its inverse */
        float r[9] = {cb * cc, sa * sb * cc - ca * sc, ca * sb * cc + sa * sc,
                      cb * sc, sa * sb * sc + ca * cc, ca * sb * sc - sa * cc,
                      -sb,     sa * cb,                ca * cb};
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                n.p[i * 3 + j] = r[j * 3 + i];
    }
    if (n.op == SC_TWIST || n.op == SC_BEND)
        s->warps = true;
    if (n.op == SC_DISPLACE)
        s->displaced += fabsf(n.p[0]);
    s->nodes[index] = n;
    float inner_color[3] = {color[0], color[1], color[2]};
    int inner_bone = bone;
    if (n.op == SC_PAINT)
        memcpy(inner_color, n.p, sizeof inner_color);
    if (n.op == SC_BONE) {
        inner_bone = (int)n.p[0];
        s->has_bones = true;
    }
    int children = n.op >= SC_UNION && n.op <= SC_INTERSECT ? 2 : n.op >= SC_MOVE ? 1 : 0;
    if (children >= 1) {
        int a = sc_parse(s, inner_color, inner_bone, depth + 1);
        s->nodes[index].a = a;
    }
    if (children == 2) {
        int b = sc_parse(s, inner_color, inner_bone, depth + 1);
        s->nodes[index].b = b;
    }
    return index;
}
static bool sc_load(Sculpt *s, const double *program, long length) {
    memset(s, 0, sizeof *s);
    s->program = program;
    s->length = length;
    float white[3] = {1, 1, 1};
    if (!program || length <= 0)
        s->failed = true;
    else
        sc_parse(s, white, -1, 0);
    if (s->at != s->length)
        s->failed = true;
    return !s->failed;
}
static void sc_free(Sculpt *s) {
    free(s->nodes);
    s->nodes = NULL;
}

static float sc_len2(float x, float y) {
    return sqrtf(x * x + y * y);
}
static float sc_len3(float x, float y, float z) {
    return sqrtf(x * x + y * y + z * z);
}
static float sc_clampf(float x, float lo, float hi) {
    return x < lo ? lo : x > hi ? hi : x;
}
/* A cone with round ends between a and b, radius ra at a and rb at b (Inigo Quilez's). */
static float sc_round_cone(const float p[3], const float a[3], const float b[3], float ra, float rb) {
    float ba[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    float l2 = ba[0] * ba[0] + ba[1] * ba[1] + ba[2] * ba[2];
    float pa[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    if (l2 < 1e-12f)
        return sc_len3(pa[0], pa[1], pa[2]) - fmaxf(ra, rb);
    float rr = ra - rb, a2 = l2 - rr * rr, il2 = 1.0f / l2;
    float y = pa[0] * ba[0] + pa[1] * ba[1] + pa[2] * ba[2], z = y - l2;
    float xv[3] = {pa[0] * l2 - ba[0] * y, pa[1] * l2 - ba[1] * y, pa[2] * l2 - ba[2] * y};
    float x2 = xv[0] * xv[0] + xv[1] * xv[1] + xv[2] * xv[2];
    float y2 = y * y * l2, z2 = z * z * l2;
    float k = (rr > 0 ? 1.0f : rr < 0 ? -1.0f : 0.0f) * rr * rr * x2;
    if (a2 <= 0) /* one end swallows the other */
        return fminf(sc_len3(pa[0], pa[1], pa[2]) - ra,
                     sc_len3(p[0] - b[0], p[1] - b[1], p[2] - b[2]) - rb);
    if ((z > 0 ? 1.0f : z < 0 ? -1.0f : 0.0f) * a2 * z2 > k)
        return sqrtf(x2 + z2) * il2 - rb;
    if ((y > 0 ? 1.0f : y < 0 ? -1.0f : 0.0f) * a2 * y2 < k)
        return sqrtf(x2 + y2) * il2 - ra;
    return (sqrtf(x2 * a2 * il2) + y * rr) * il2 - ra;
}
/* The signed distance to a closed polygon in 2D (negative inside). */
static float sc_polygon(const double *v, int n, float px, float py) {
    float dx = px - (float)v[0], dy = py - (float)v[1];
    float d = dx * dx + dy * dy, s = 1;
    for (int i = 0, j = n - 1; i < n; j = i, i++) {
        float vix = (float)v[i * 2], viy = (float)v[i * 2 + 1];
        float vjx = (float)v[j * 2], vjy = (float)v[j * 2 + 1];
        float ex = vjx - vix, ey = vjy - viy, wx = px - vix, wy = py - viy;
        float ee = ex * ex + ey * ey;
        float t = ee > 1e-12f ? sc_clampf((wx * ex + wy * ey) / ee, 0, 1) : 0;
        float bx = wx - ex * t, by = wy - ey * t;
        d = fminf(d, bx * bx + by * by);
        bool c1 = py >= viy, c2 = py < vjy, c3 = ex * wy > ey * wx;
        if ((c1 && c2 && c3) || (!c1 && !c2 && !c3))
            s = -s;
    }
    return s * sqrtf(d);
}
/* The distance to an open line through points in 2D. */
static float sc_polyline(const double *v, int n, float px, float py) {
    float d = 1e9f;
    for (int i = 0; i + 1 < n; i++) {
        float ax = (float)v[i * 2], ay = (float)v[i * 2 + 1];
        float ex = (float)v[i * 2 + 2] - ax, ey = (float)v[i * 2 + 3] - ay;
        float wx = px - ax, wy = py - ay, ee = ex * ex + ey * ey;
        float t = ee > 1e-12f ? sc_clampf((wx * ex + wy * ey) / ee, 0, 1) : 0;
        d = fminf(d, sc_len2(wx - ex * t, wy - ey * t));
    }
    return d;
}
/* Rounds the corners of a 2D distance `inside` extruded to a half depth `h`. */
static float sc_extrusion(float inside, float z, float h, float round) {
    float wx = inside + round, wy = fabsf(z) - h + round;
    return fminf(fmaxf(wx, wy), 0.0f) + sc_len2(fmaxf(wx, 0), fmaxf(wy, 0)) - round;
}
/* A pattern's mix toward its color at p, 0 to 1 (see aperture.fw's Shape.pattern). */
static float sc_pattern(const ScNode *n, const float p[3]) {
    int kind = (int)n->p[3];
    float scale = n->p[4], amount = n->p[5], soft = fmaxf(n->p[6], 1e-4f);
    unsigned seed = (unsigned)n->p[7];
    int axis = sc_clampf(n->p[8], 0, 2);
    float x = p[0] * scale, y = p[1] * scale, z = p[2] * scale, v = 0;
    switch (kind) {
    case 0: /* blotches */
        v = sc_fbm3(x, y, z, 4, seed) * 0.5f + 0.5f;
        return sc_clampf((v - (1 - amount)) / soft + 0.5f, 0, 1);
    case 1: { /* spots */
        float f1, f2, id;
        sc_cells3p(x, y, z, seed, 0, 0.9f, &f1, &f2, &id);
        if (id > amount)
            return 0;
        return sc_clampf((0.38f - f1) / soft + 0.5f, 0, 1);
    }
    case 2: { /* stripes across the axis, wavy */
        float along = p[axis] * scale + sc_fbm3(x * 0.5f, y * 0.5f, z * 0.5f, 3, seed) * 0.6f;
        v = sinf(along * 2 * (float)M_PI) * 0.5f + 0.5f;
        return sc_clampf((v - (1 - amount)) / soft + 0.5f, 0, 1);
    }
    case 3: /* a gradient along the axis: from `scale` (none) to `amount` (all) */
        return sc_clampf((p[axis] - n->p[4]) / (n->p[5] - n->p[4] + (n->p[5] == n->p[4] ? 1e-4f : 0)), 0, 1);
    case 4: /* speckles: fine grain */
        v = sc_noise3(x * 4, y * 4, z * 4, seed) * 0.5f + 0.5f;
        return sc_clampf((v - (1 - amount)) / soft + 0.5f, 0, 1);
    default: /* the side facing the axis: belly (y below) or back */
        return 0;
    }
}

/* The distance from p to the shape below node i, its color (when `color` is given), and each
   solid's distance by bone (when `bones` is given). */
static float sc_eval(const Sculpt *s, int i, const float p[3], float *color, float *bones) {
    const ScNode *n = &s->nodes[i];
    float q[3];
    float d;
    switch (n->op) {
    case SC_SPHERE:
        d = sc_len3(p[0], p[1], p[2]) - n->p[0];
        break;
    case SC_BOX: {
        float r = fminf(n->p[3], fminf(n->p[0], fminf(n->p[1], n->p[2])));
        float ax = fabsf(p[0]) - n->p[0] + r, ay = fabsf(p[1]) - n->p[1] + r,
              az = fabsf(p[2]) - n->p[2] + r;
        d = sc_len3(fmaxf(ax, 0), fmaxf(ay, 0), fmaxf(az, 0)) + fminf(fmaxf(ax, fmaxf(ay, az)), 0) - r;
        break;
    }
    case SC_ELLIPSOID: {
        float rx = fmaxf(n->p[0], 1e-5f), ry = fmaxf(n->p[1], 1e-5f), rz = fmaxf(n->p[2], 1e-5f);
        float k0 = sc_len3(p[0] / rx, p[1] / ry, p[2] / rz);
        float k1 = sc_len3(p[0] / (rx * rx), p[1] / (ry * ry), p[2] / (rz * rz));
        d = k1 > 1e-9f ? k0 * (k0 - 1) / k1 : -fminf(rx, fminf(ry, rz));
        break;
    }
    case SC_CAPSULE:
        d = sc_round_cone(p, n->p, n->p + 3, n->p[6], n->p[7]);
        break;
    case SC_TORUS:
        d = sc_len2(sc_len2(p[0], p[2]) - n->p[0], p[1]) - n->p[1];
        break;
    case SC_CYLINDER: {
        float r = fminf(n->p[2], fminf(n->p[0], n->p[1]));
        float dx = sc_len2(p[0], p[2]) - n->p[0] + r, dy = fabsf(p[1]) - n->p[1] + r;
        d = fminf(fmaxf(dx, dy), 0) + sc_len2(fmaxf(dx, 0), fmaxf(dy, 0)) - r;
        break;
    }
    case SC_CONE: { /* radius p0 at the bottom, p1 at the top, half height p2, rounded p3 */
        float r = n->p[3], h = fmaxf(n->p[2] - r, 1e-5f);
        float r1 = fmaxf(n->p[0] - r, 0), r2 = fmaxf(n->p[1] - r, 0);
        float qx = sc_len2(p[0], p[2]), qy = p[1];
        float k1x = r2, k1y = h, k2x = r2 - r1, k2y = 2 * h;
        float cax = qx - fminf(qx, qy < 0 ? r1 : r2), cay = fabsf(qy) - h;
        float kk = k2x * k2x + k2y * k2y;
        float t = sc_clampf(((k1x - qx) * k2x + (k1y - qy) * k2y) / kk, 0, 1);
        float cbx = qx - k1x + k2x * t, cby = qy - k1y + k2y * t;
        float sgn = cbx < 0 && cay < 0 ? -1.0f : 1.0f;
        d = sgn * sqrtf(fminf(cax * cax + cay * cay, cbx * cbx + cby * cby)) - r;
        break;
    }
    case SC_EXTRUDE: /* an outline in x and y, p0 deep along z, corners rounded by p1 */
        d = sc_extrusion(sc_polygon(n->points, n->count, p[0], p[1]), p[2], n->p[0] / 2, n->p[1]);
        break;
    case SC_LATHE: { /* an outline of (radius, height) turned around y; a wall when p0 > 0 */
        float qx = sc_len2(p[0], p[2]), qy = p[1];
        d = n->p[0] > 0 ? sc_polyline(n->points, n->count, qx, qy) - n->p[0]
                        : sc_polygon(n->points, n->count, qx, qy);
        break;
    }
    case SC_TUBE: { /* round cones through points of (x, y, z, radius) */
        const double *v = n->points;
        d = 1e9f;
        if (n->count == 1) {
            d = sc_len3(p[0] - (float)v[0], p[1] - (float)v[1], p[2] - (float)v[2]) - (float)v[3];
            break;
        }
        for (int k = 0; k + 1 < n->count; k++) {
            float a[3] = {(float)v[k * 4], (float)v[k * 4 + 1], (float)v[k * 4 + 2]};
            float b[3] = {(float)v[k * 4 + 4], (float)v[k * 4 + 5], (float)v[k * 4 + 6]};
            d = fminf(d, sc_round_cone(p, a, b, (float)v[k * 4 + 3], (float)v[k * 4 + 7]));
        }
        break;
    }
    case SC_EMPTY:
        d = 1e9f;
        break;
    case SC_UNION:
    case SC_SUBTRACT:
    case SC_INTERSECT: {
        float ca[3], cb[3];
        float da = sc_eval(s, n->a, p, color ? ca : NULL, bones);
        float db = sc_eval(s, n->b, p, color ? cb : NULL, bones);
        float k = n->p[0], h;
        if (n->op == SC_UNION) {
            if (k > 0) {
                h = sc_clampf(0.5f + 0.5f * (db - da) / k, 0, 1);
                d = db + (da - db) * h - k * h * (1 - h);
            } else {
                h = da < db ? 1.0f : 0.0f;
                d = fminf(da, db);
            }
            if (color)
                for (int c = 0; c < 3; c++)
                    color[c] = cb[c] + (ca[c] - cb[c]) * h;
        } else if (n->op == SC_SUBTRACT) {
            if (k > 0) {
                h = sc_clampf(0.5f - 0.5f * (da + db) / k, 0, 1);
                d = da + (-db - da) * h + k * h * (1 - h);
            } else {
                h = -db > da ? 1.0f : 0.0f;
                d = fmaxf(da, -db);
            }
            if (color)
                for (int c = 0; c < 3; c++)
                    color[c] = ca[c] + (cb[c] - ca[c]) * h;
        } else {
            if (k > 0) {
                h = sc_clampf(0.5f - 0.5f * (db - da) / k, 0, 1);
                d = db + (da - db) * h + k * h * (1 - h);
            } else {
                h = da > db ? 1.0f : 0.0f;
                d = fmaxf(da, db);
            }
            if (color)
                for (int c = 0; c < 3; c++)
                    color[c] = cb[c] + (ca[c] - cb[c]) * h;
        }
        return d;
    }
    case SC_MOVE:
        q[0] = p[0] - n->p[0], q[1] = p[1] - n->p[1], q[2] = p[2] - n->p[2];
        return sc_eval(s, n->a, q, color, bones);
    case SC_TURN:
        for (int r = 0; r < 3; r++)
            q[r] = n->p[r * 3] * p[0] + n->p[r * 3 + 1] * p[1] + n->p[r * 3 + 2] * p[2];
        return sc_eval(s, n->a, q, color, bones);
    case SC_SCALE: {
        float k = fabsf(n->p[0]) > 1e-6f ? n->p[0] : 1e-6f;
        q[0] = p[0] / k, q[1] = p[1] / k, q[2] = p[2] / k;
        return sc_eval(s, n->a, q, color, bones) * fabsf(k);
    }
    case SC_MIRROR: /* folds the axes marked by p0..p2 onto their positive side */
        for (int c = 0; c < 3; c++)
            q[c] = n->p[c] != 0 ? fabsf(p[c]) : p[c];
        return sc_eval(s, n->a, q, color, bones);
    case SC_REFLECT: /* flips the axes marked */
        for (int c = 0; c < 3; c++)
            q[c] = n->p[c] != 0 ? -p[c] : p[c];
        return sc_eval(s, n->a, q, color, bones);
    case SC_TWIST: { /* around y, p0 radians per unit up */
        float a = -n->p[0] * p[1], c = cosf(a), sn = sinf(a);
        q[0] = c * p[0] - sn * p[2], q[1] = p[1], q[2] = sn * p[0] + c * p[2];
        return sc_eval(s, n->a, q, color, bones);
    }
    case SC_BEND: { /* x curls toward y, p0 radians per unit along x */
        float a = n->p[0] * p[0], c = cosf(a), sn = sinf(a);
        q[0] = c * p[0] - sn * p[1], q[1] = sn * p[0] + c * p[1], q[2] = p[2];
        return sc_eval(s, n->a, q, color, bones);
    }
    case SC_ROUND:
        return sc_eval(s, n->a, p, color, bones) - n->p[0];
    case SC_SHELL:
        return fabsf(sc_eval(s, n->a, p, color, bones)) - n->p[0];
    case SC_DISPLACE: { /* amount, scale, seed, kind */
        d = sc_eval(s, n->a, p, color, bones);
        float k = n->p[1];
        unsigned seed = (unsigned)n->p[2];
        int kind = (int)n->p[3];
        float x = p[0] * k, y = p[1] * k, z = p[2] * k, v;
        if (kind == 1) /* ridges and creases */
            v = 1 - 2 * fabsf(sc_fbm3(x, y, z, 4, seed)) * 1.6f;
        else if (kind == 2) { /* lumps: cells bulging out */
            float f1, f2, id;
            sc_cells3p(x, y, z, seed, 0, 0.9f, &f1, &f2, &id);
            v = 1 - f1 * 2.2f;
        } else if (kind == 3) /* fine grain */
            v = sc_noise3(x, y, z, seed);
        else
            v = sc_fbm3(x, y, z, 4, seed) * 1.6f;
        return d - n->p[0] * sc_clampf(v, -1, 1);
    }
    case SC_PAINT:
        return sc_eval(s, n->a, p, color, bones);
    case SC_PATTERN: {
        d = sc_eval(s, n->a, p, color, bones);
        if (color) {
            float t = sc_pattern(n, p);
            for (int c = 0; c < 3; c++)
                color[c] += (n->p[c] - color[c]) * t;
        }
        return d;
    }
    case SC_BONE:
        return sc_eval(s, n->a, p, color, bones);
    default:
        return 1e9f;
    }
    if (color)
        memcpy(color, n->color, 3 * sizeof(float));
    if (bones && n->bone >= 0 && n->bone < AP_MAX_JOINTS && d < bones[n->bone])
        bones[n->bone] = d;
    return d;
}

/* A box around the shape below node i (in its parent's space), loose where it must be. */
static void sc_bounds(const Sculpt *s, int i, float lo[3], float hi[3]) {
    const ScNode *n = &s->nodes[i];
    float r;
    switch (n->op) {
    case SC_SPHERE:
        for (int c = 0; c < 3; c++)
            lo[c] = -n->p[0], hi[c] = n->p[0];
        return;
    case SC_BOX:
    case SC_ELLIPSOID:
        for (int c = 0; c < 3; c++)
            lo[c] = -n->p[c], hi[c] = n->p[c];
        return;
    case SC_CAPSULE:
        r = fmaxf(n->p[6], n->p[7]);
        for (int c = 0; c < 3; c++)
            lo[c] = fminf(n->p[c], n->p[3 + c]) - r, hi[c] = fmaxf(n->p[c], n->p[3 + c]) + r;
        return;
    case SC_TORUS:
        r = n->p[0] + n->p[1];
        lo[0] = lo[2] = -r, hi[0] = hi[2] = r, lo[1] = -n->p[1], hi[1] = n->p[1];
        return;
    case SC_CYLINDER:
    case SC_CONE:
        r = n->op == SC_CYLINDER ? n->p[0] : fmaxf(n->p[0], n->p[1]);
        lo[0] = lo[2] = -r, hi[0] = hi[2] = r;
        lo[1] = -(n->op == SC_CYLINDER ? n->p[1] : n->p[2]), hi[1] = -lo[1];
        return;
    case SC_EXTRUDE:
        lo[0] = lo[1] = 1e9f, hi[0] = hi[1] = -1e9f;
        for (int k = 0; k < n->count; k++)
            for (int c = 0; c < 2; c++) {
                lo[c] = fminf(lo[c], (float)n->points[k * 2 + c]);
                hi[c] = fmaxf(hi[c], (float)n->points[k * 2 + c]);
            }
        lo[2] = -n->p[0] / 2, hi[2] = n->p[0] / 2;
        return;
    case SC_LATHE:
        r = 0, lo[1] = 1e9f, hi[1] = -1e9f;
        for (int k = 0; k < n->count; k++) {
            r = fmaxf(r, fabsf((float)n->points[k * 2]));
            lo[1] = fminf(lo[1], (float)n->points[k * 2 + 1]);
            hi[1] = fmaxf(hi[1], (float)n->points[k * 2 + 1]);
        }
        r += n->p[0];
        lo[0] = lo[2] = -r, hi[0] = hi[2] = r, lo[1] -= n->p[0], hi[1] += n->p[0];
        return;
    case SC_TUBE:
        for (int c = 0; c < 3; c++)
            lo[c] = 1e9f, hi[c] = -1e9f;
        for (int k = 0; k < n->count; k++)
            for (int c = 0; c < 3; c++) {
                float v = (float)n->points[k * 4 + c], rad = (float)n->points[k * 4 + 3];
                lo[c] = fminf(lo[c], v - rad), hi[c] = fmaxf(hi[c], v + rad);
            }
        return;
    case SC_EMPTY:
        for (int c = 0; c < 3; c++)
            lo[c] = 1e9f, hi[c] = -1e9f;
        return;
    case SC_UNION:
    case SC_SUBTRACT:
    case SC_INTERSECT: {
        float la[3], ha[3], lb[3], hb[3];
        sc_bounds(s, n->a, la, ha);
        sc_bounds(s, n->b, lb, hb);
        for (int c = 0; c < 3; c++) {
            if (n->op == SC_UNION)
                lo[c] = fminf(la[c], lb[c]), hi[c] = fmaxf(ha[c], hb[c]);
            else if (n->op == SC_SUBTRACT)
                lo[c] = la[c], hi[c] = ha[c];
            else
                lo[c] = fmaxf(la[c], lb[c]), hi[c] = fminf(ha[c], hb[c]);
            lo[c] -= n->p[0] * 0.25f, hi[c] += n->p[0] * 0.25f;
        }
        return;
    }
    default:
        break;
    }
    float l[3], h[3];
    sc_bounds(s, n->a, l, h);
    if (l[0] > h[0]) { /* empty */
        memcpy(lo, l, sizeof l);
        memcpy(hi, h, sizeof h);
        return;
    }
    switch (n->op) {
    case SC_MOVE:
        for (int c = 0; c < 3; c++)
            lo[c] = l[c] + n->p[c], hi[c] = h[c] + n->p[c];
        return;
    case SC_TURN: /* the corners, turned forward (the transpose of the stored inverse) */
        for (int c = 0; c < 3; c++)
            lo[c] = 1e9f, hi[c] = -1e9f;
        for (int k = 0; k < 8; k++) {
            float v[3] = {k & 1 ? h[0] : l[0], k & 2 ? h[1] : l[1], k & 4 ? h[2] : l[2]};
            for (int row = 0; row < 3; row++) {
                float w = n->p[row] * v[0] + n->p[3 + row] * v[1] + n->p[6 + row] * v[2];
                lo[row] = fminf(lo[row], w), hi[row] = fmaxf(hi[row], w);
            }
        }
        return;
    case SC_SCALE:
        for (int c = 0; c < 3; c++) {
            float a = l[c] * n->p[0], b = h[c] * n->p[0];
            lo[c] = fminf(a, b), hi[c] = fmaxf(a, b);
        }
        return;
    case SC_MIRROR:
        for (int c = 0; c < 3; c++) {
            if (n->p[c] != 0) {
                float m = fmaxf(fabsf(l[c]), fabsf(h[c]));
                lo[c] = -m, hi[c] = m;
            } else
                lo[c] = l[c], hi[c] = h[c];
        }
        return;
    case SC_REFLECT:
        for (int c = 0; c < 3; c++) {
            lo[c] = n->p[c] != 0 ? -h[c] : l[c];
            hi[c] = n->p[c] != 0 ? -l[c] : h[c];
        }
        return;
    case SC_TWIST:
        r = fmaxf(fmaxf(fabsf(l[0]), fabsf(h[0])), fmaxf(fabsf(l[2]), fabsf(h[2]))) * 1.4143f;
        lo[0] = lo[2] = -r, hi[0] = hi[2] = r, lo[1] = l[1], hi[1] = h[1];
        return;
    case SC_BEND:
        r = 0;
        for (int c = 0; c < 2; c++)
            r = fmaxf(r, fmaxf(fabsf(l[c]), fabsf(h[c])));
        r *= 1.4143f;
        lo[0] = lo[1] = -r, hi[0] = hi[1] = r, lo[2] = l[2], hi[2] = h[2];
        return;
    default: { /* modifiers that grow the shape */
        float grow = n->op == SC_ROUND || n->op == SC_SHELL || n->op == SC_DISPLACE ? fabsf(n->p[0]) : 0;
        for (int c = 0; c < 3; c++)
            lo[c] = l[c] - grow, hi[c] = h[c] + grow;
        return;
    }
    }
}

static float sc_at(const Sculpt *s, float x, float y, float z) {
    float p[3] = {x, y, z};
    return sc_eval(s, 0, p, NULL, NULL);
}
static void sc_gradient(const Sculpt *s, const float p[3], float e, float g[3]) {
    /* the tetrahedron technique: four samples instead of six */
    float a = sc_at(s, p[0] + e, p[1] - e, p[2] - e), b = sc_at(s, p[0] - e, p[1] - e, p[2] + e);
    float c = sc_at(s, p[0] - e, p[1] + e, p[2] - e), d = sc_at(s, p[0] + e, p[1] + e, p[2] + e);
    g[0] = a - b - c + d, g[1] = -a - b + c + d, g[2] = -a + b - c + d;
    float l = sc_len3(g[0], g[1], g[2]);
    if (l > 1e-12f)
        g[0] /= l, g[1] /= l, g[2] /= l;
    else
        g[0] = 0, g[1] = 1, g[2] = 0;
}

/* Options of meshing (see aperture.fw's Shape.mesh and Rig.skin). */
typedef struct {
    int detail;          /* cells along the longest side */
    float occlusion;     /* how much creases darken, 0 to 1 */
    float wear;          /* how much worn edges take wear_color, 0 to 1 */
    float wear_color[3];
    float blend;         /* skinning: how far weights blend between parts */
    const double *segments; /* skinning without bone tags: (bone, ax, ay, az, bx, by, bz) */
    int segment_count;
    bool skin;
} ScOptions;

static float sc_segment_distance(const double *g, const float p[3]) {
    float a[3] = {(float)g[1], (float)g[2], (float)g[3]};
    float e[3] = {(float)g[4] - a[0], (float)g[5] - a[1], (float)g[6] - a[2]};
    float w[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]};
    float ee = e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
    float t = ee > 1e-12f ? sc_clampf((w[0] * e[0] + w[1] * e[1] + w[2] * e[2]) / ee, 0, 1) : 0;
    return sc_len3(w[0] - e[0] * t, w[1] - e[1] * t, w[2] - e[2] * t);
}

/* Meshes a shape with surface nets: distances on a grid (skipping blocks the surface cannot
   reach), a vertex in every cell the surface crosses, pulled onto the surface, and a quad
   across every crossed grid edge. Normals come from the field, so the mesh shades smoothly.
   Builds into the mesh builder and returns the mesh, or 0. */
static long sc_mesh(Sculpt *s, const ScOptions *o) {
    float lo[3], hi[3];
    sc_bounds(s, 0, lo, hi);
    if (!(lo[0] <= hi[0] && lo[1] <= hi[1] && lo[2] <= hi[2]) || hi[0] - lo[0] > 1e6f) {
        fail("the shape is empty");
        return 0;
    }
    float extent = fmaxf(hi[0] - lo[0], fmaxf(hi[1] - lo[1], hi[2] - lo[2]));
    int detail = o->detail < 8 ? 8 : o->detail > 400 ? 400 : o->detail;
    float cell = extent / (float)detail;
    if (cell <= 0) {
        fail("the shape has no size");
        return 0;
    }
    int nx = (int)ceilf((hi[0] - lo[0]) / cell) + 5, ny = (int)ceilf((hi[1] - lo[1]) / cell) + 5,
        nz = (int)ceilf((hi[2] - lo[2]) / cell) + 5;
    size_t total = (size_t)nx * ny * nz;
    if (total > 64u * 1024 * 1024) {
        fail("the shape is too detailed to mesh (%d by %d by %d)", nx, ny, nz);
        return 0;
    }
    float origin[3] = {lo[0] - 2 * cell, lo[1] - 2 * cell, lo[2] - 2 * cell};
    float *field = malloc(total * sizeof(float));
    unsigned char *exact = calloc(total, 1);
    int *vertex = malloc(total * sizeof(int));
    if (!field || !exact || !vertex) {
        free(field), free(exact), free(vertex);
        fail("out of memory meshing a shape");
        return 0;
    }
#define SC_AT(i, j, k) ((size_t)(i) + (size_t)nx * ((size_t)(j) + (size_t)ny * (size_t)(k)))
    /* Blocks of 8 cells: when the surface is surely farther than the block reaches, its
       points take the center's distance (only the sign matters there). */
    const int B = 8;
    float reach = (float)B * cell * 0.8660254f;
    float slack = s->warps ? 1e9f : reach * 1.25f + s->displaced * 1.5f + cell;
    for (int bk = 0; bk < nz; bk += B)
        for (int bj = 0; bj < ny; bj += B)
            for (int bi = 0; bi < nx; bi += B) {
                int ei = bi + B < nx ? bi + B : nx - 1, ej = bj + B < ny ? bj + B : ny - 1,
                    ek = bk + B < nz ? bk + B : nz - 1;
                float center = sc_at(s, origin[0] + (bi + ei) * 0.5f * cell,
                                     origin[1] + (bj + ej) * 0.5f * cell,
                                     origin[2] + (bk + ek) * 0.5f * cell);
                bool far = fabsf(center) > slack;
                for (int k = bk; k <= ek; k++)
                    for (int j = bj; j <= ej; j++)
                        for (int i = bi; i <= ei; i++) {
                            size_t at = SC_AT(i, j, k);
                            if (exact[at])
                                continue;
                            if (far)
                                field[at] = center;
                            else {
                                field[at] = sc_at(s, origin[0] + i * cell, origin[1] + j * cell,
                                                  origin[2] + k * cell);
                                exact[at] = 1;
                            }
                        }
            }
    free(exact);
    ap_mesh_begin();
    int nbones = 0;
    if (o->skin) {
        if (s->has_bones) {
            for (int i = 0; i < s->count; i++)
                if (s->nodes[i].bone + 1 > nbones)
                    nbones = s->nodes[i].bone + 1;
        } else
            for (int g = 0; g < o->segment_count; g++)
                if ((int)o->segments[g * 7] + 1 > nbones)
                    nbones = (int)o->segments[g * 7] + 1;
        if (nbones > AP_MAX_JOINTS)
            nbones = AP_MAX_JOINTS;
    }
    float bones[AP_MAX_JOINTS];
    float ao_reach = extent * 0.07f;
    float wear_radius = extent * 0.02f;
    static const int corner[8][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
                                     {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}};
    static const int edge[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3},
                                    {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (size_t i = 0; i < total; i++)
        vertex[i] = -1;
    for (int k = 0; k + 1 < nz; k++)
        for (int j = 0; j + 1 < ny; j++)
            for (int i = 0; i + 1 < nx; i++) {
                float v[8];
                int inside = 0;
                for (int c = 0; c < 8; c++) {
                    v[c] = field[SC_AT(i + corner[c][0], j + corner[c][1], k + corner[c][2])];
                    inside += v[c] < 0;
                }
                if (inside == 0 || inside == 8)
                    continue;
                /* the average of where the edges cross */
                float p[3] = {0, 0, 0};
                int crossings = 0;
                for (int e = 0; e < 12; e++) {
                    float a = v[edge[e][0]], b = v[edge[e][1]];
                    if ((a < 0) == (b < 0))
                        continue;
                    float t = a / (a - b);
                    for (int c = 0; c < 3; c++)
                        p[c] += corner[edge[e][0]][c] + (corner[edge[e][1]][c] - corner[edge[e][0]][c]) * t;
                    crossings++;
                }
                float cell_lo[3] = {origin[0] + i * cell, origin[1] + j * cell, origin[2] + k * cell};
                for (int c = 0; c < 3; c++)
                    p[c] = cell_lo[c] + p[c] / (float)crossings * cell;
                /* pulled onto the surface along the field, staying near the cell */
                float g[3];
                for (int step = 0; step < 3; step++) {
                    float d = sc_at(s, p[0], p[1], p[2]);
                    if (fabsf(d) < cell * 0.001f)
                        break;
                    sc_gradient(s, p, cell * 0.1f, g);
                    for (int c = 0; c < 3; c++)
                        p[c] = sc_clampf(p[c] - g[c] * d, cell_lo[c] - cell * 0.5f,
                                         cell_lo[c] + cell * 1.5f);
                }
                float normal[3];
                sc_gradient(s, p, cell * 0.25f, normal);
                float color[3];
                sc_eval(s, 0, p, color, NULL);
                /* creases: how much the field closes in above the surface */
                if (o->occlusion > 0) {
                    float occ = 0, weight = 1, total_weight = 0;
                    for (int t = 1; t <= 5; t++) {
                        float h = ao_reach * (float)t / 5;
                        float d = sc_at(s, p[0] + normal[0] * h, p[1] + normal[1] * h,
                                        p[2] + normal[2] * h);
                        occ += (h - fmaxf(d, 0)) / ao_reach * weight;
                        total_weight += weight * (float)t / 5;
                        weight *= 0.8f;
                    }
                    float ao = sc_clampf(1 - occ / total_weight * 1.6f, 0, 1);
                    ao = 1 - (1 - ao) * o->occlusion;
                    for (int c = 0; c < 3; c++)
                        color[c] *= ao;
                }
                /* worn edges: where the surface curves sharply outward, broken up by noise */
                if (o->wear > 0) {
                    float e = fmaxf(wear_radius * 0.5f, cell);
                    float sum = sc_at(s, p[0] + e, p[1], p[2]) + sc_at(s, p[0] - e, p[1], p[2]) +
                                sc_at(s, p[0], p[1] + e, p[2]) + sc_at(s, p[0], p[1] - e, p[2]) +
                                sc_at(s, p[0], p[1], p[2] + e) + sc_at(s, p[0], p[1], p[2] - e) -
                                6 * sc_at(s, p[0], p[1], p[2]);
                    float curvature = sum / (e * e) * wear_radius * 0.5f;
                    float breakup = sc_fbm3(p[0] / wear_radius * 0.6f, p[1] / wear_radius * 0.6f,
                                            p[2] / wear_radius * 0.6f, 3, 77) * 0.5f + 0.5f;
                    float w = sc_clampf((curvature - 0.35f) / 0.5f, 0, 1) * sc_clampf(breakup * 1.6f - 0.2f, 0, 1);
                    w *= o->wear;
                    for (int c = 0; c < 3; c++)
                        color[c] += (o->wear_color[c] - color[c]) * w;
                }
                ap_mesh_color((long)(sc_clampf(color[0], 0, 1) * 255 + 0.5f),
                              (long)(sc_clampf(color[1], 0, 1) * 255 + 0.5f),
                              (long)(sc_clampf(color[2], 0, 1) * 255 + 0.5f), 255);
                long index = ap_mesh_vertex(p[0], p[1], p[2], normal[0], normal[1], normal[2],
                                            p[0] + p[2], p[1]);
                vertex[SC_AT(i, j, k)] = (int)index;
                if (nbones > 0) {
                    for (int b = 0; b < nbones; b++)
                        bones[b] = 1e9f;
                    if (s->has_bones)
                        sc_eval(s, 0, p, NULL, bones);
                    else
                        for (int g2 = 0; g2 < o->segment_count; g2++) {
                            int b = (int)o->segments[g2 * 7];
                            if (b >= 0 && b < nbones) {
                                float d = sc_segment_distance(o->segments + g2 * 7, p);
                                if (d < bones[b])
                                    bones[b] = d;
                            }
                        }
                    /* the four nearest parts, weighted by how much nearer the nearest is */
                    int pick[4] = {-1, -1, -1, -1};
                    for (int b = 0; b < nbones; b++) {
                        if (bones[b] >= 1e8f)
                            continue;
                        for (int slot = 0; slot < 4; slot++)
                            if (pick[slot] < 0 || bones[b] < bones[pick[slot]]) {
                                for (int m = 3; m > slot; m--)
                                    pick[m] = pick[m - 1];
                                pick[slot] = b;
                                break;
                            }
                    }
                    Vertex3 *out = &A.build_vertices[index];
                    float blend = fmaxf(o->blend, 1e-4f), sum = 0, w[4] = {0, 0, 0, 0};
                    for (int slot = 0; slot < 4; slot++)
                        if (pick[slot] >= 0) {
                            float gap = (bones[pick[slot]] - bones[pick[0]]) / blend;
                            w[slot] = gap < 4 ? expf(-gap * gap) : 0;
                            sum += w[slot];
                        }
                    for (int slot = 0; slot < 4; slot++) {
                        out->joints[slot] = (unsigned short)(pick[slot] >= 0 ? pick[slot] : 0);
                        out->weights[slot] = sum > 0 ? w[slot] / sum : (slot == 0 ? 1.0f : 0.0f);
                    }
                }
            }
    /* a quad across every grid edge the surface crosses, from the four cells around it */
    for (int k = 1; k + 1 < nz; k++)
        for (int j = 1; j + 1 < ny; j++)
            for (int i = 1; i + 1 < nx; i++) {
                float here = field[SC_AT(i, j, k)];
                for (int axis = 0; axis < 3; axis++) {
                    int di = axis == 0, dj = axis == 1, dk = axis == 2;
                    float there = field[SC_AT(i + di, j + dj, k + dk)];
                    if ((here < 0) == (there < 0))
                        continue;
                    /* the cells sharing the edge: offsets in the two other axes */
                    int u[3] = {0, 0, 0}, w[3] = {0, 0, 0};
                    u[(axis + 1) % 3] = 1;
                    w[(axis + 2) % 3] = 1;
                    int q[4] = {
                        vertex[SC_AT(i - u[0] - w[0], j - u[1] - w[1], k - u[2] - w[2])],
                        vertex[SC_AT(i - w[0], j - w[1], k - w[2])],
                        vertex[SC_AT(i, j, k)],
                        vertex[SC_AT(i - u[0], j - u[1], k - u[2])]};
                    if (q[0] < 0 || q[1] < 0 || q[2] < 0 || q[3] < 0)
                        continue;
                    if (here > 0) { /* facing out of the solid */
                        int t = q[1];
                        q[1] = q[3];
                        q[3] = t;
                    }
                    /* split along the shorter diagonal */
                    Vertex3 *a = &A.build_vertices[q[0]], *b = &A.build_vertices[q[1]],
                            *c = &A.build_vertices[q[2]], *d = &A.build_vertices[q[3]];
                    float ac = sc_len3(a->x - c->x, a->y - c->y, a->z - c->z);
                    float bd = sc_len3(b->x - d->x, b->y - d->y, b->z - d->z);
                    if (ac <= bd) {
                        ap_mesh_triangle(q[0], q[1], q[2]);
                        ap_mesh_triangle(q[0], q[2], q[3]);
                    } else {
                        ap_mesh_triangle(q[0], q[1], q[3]);
                        ap_mesh_triangle(q[1], q[2], q[3]);
                    }
                }
            }
#undef SC_AT
    free(field);
    free(vertex);
    if (A.build_index_count < 3) {
        fail("the shape has no surface to mesh (is it too small for its detail?)");
        return 0;
    }
    /* the faces' winding follows the field; check it once against the normals */
    double agree = 0;
    for (int t = 0; t + 2 < A.build_index_count; t += 3) {
        Vertex3 *a = &A.build_vertices[A.build_indices[t]], *b = &A.build_vertices[A.build_indices[t + 1]],
                *c = &A.build_vertices[A.build_indices[t + 2]];
        float e1[3] = {b->x - a->x, b->y - a->y, b->z - a->z}, e2[3] = {c->x - a->x, c->y - a->y, c->z - a->z};
        float n[3];
        v3_cross(n, e1, e2);
        agree += n[0] * (a->nx + b->nx + c->nx) + n[1] * (a->ny + b->ny + c->ny) + n[2] * (a->nz + b->nz + c->nz);
    }
    if (agree < 0)
        for (int t = 0; t + 2 < A.build_index_count; t += 3) {
            unsigned keep = A.build_indices[t + 1];
            A.build_indices[t + 1] = A.build_indices[t + 2];
            A.build_indices[t + 2] = keep;
        }
    return ap_mesh_end();
}

/* --- Procedural surfaces ------------------------------------------------------------------- */
enum {
    SF_STONE, SF_WOOD, SF_METAL, SF_RUST, SF_FABRIC, SF_LEATHER, SF_SKIN, SF_SCALES, SF_BARK,
    SF_BRICK, SF_TILES, SF_GROUND, SF_PLASTER, SF_MARBLE, SF_SAND, SF_PLASTIC, SF_FUR,
    SF_COUNT
};
/* One point of a surface: its height (0 to 1), how far its color goes from the first color
   toward the second (`t`) and then toward the accent (`accent`), its roughness, and how
   metallic it is. u and v run 0 to 1 across the tile; noise repeats `period` times across it. */
typedef struct {
    float height, t, accent, rough, metal;
} SfPoint;
static float sf_smooth(float a, float b, float x) {
    float t = sc_clampf((x - a) / (b - a), 0, 1);
    return t * t * (3 - 2 * t);
}
static SfPoint sf_point(int kind, float u, float v, int period, unsigned seed, float rough,
                        float metal) {
    SfPoint o = {0.5f, 0, 0, rough, metal};
    float x = u * (float)period, y = v * (float)period;
    float n = sc_fbm3p(x, y, 0.5f, 5, seed, period) * 0.5f + 0.5f;
    switch (kind) {
    case SF_STONE: {
        float f1, f2, id;
        sc_cells3p(x * 0.75f, y * 0.75f, 0.5f, seed + 1, (period * 3) / 4 > 0 ? (period * 3) / 4 : 1,
                   1.0f, &f1, &f2, &id);
        float crack = sf_smooth(0.0f, 0.09f, f2 - f1);
        float fine = sc_fbm3p(x * 4, y * 4, 0.3f, 3, seed + 2, period * 4) * 0.5f + 0.5f;
        o.height = crack * (0.55f + 0.3f * n + 0.15f * fine);
        o.t = sc_clampf(n * 0.8f + id * 0.4f - 0.2f, 0, 1);
        o.accent = 1 - crack;
        o.rough = rough * (0.85f + 0.15f * fine);
        break;
    }
    case SF_WOOD: {
        /* long grain along v: growth rings cut lengthwise, gently wavering, with fine pores */
        float warp = sc_fbm3p(x * 0.35f, y * 0.12f, 0.2f, 4, seed, period) * 2.2f;
        float rings = x * 1.5f + warp;
        float ring = rings - floorf(rings);
        float late = sf_smooth(0.55f, 0.95f, ring) * (1 - sf_smooth(0.95f, 1.0f, ring));
        float pores = sc_noise3p(x * 14, y * 0.8f, 0.7f, seed + 3, period * 14) * 0.5f + 0.5f;
        o.t = sc_clampf(late * 0.85f + pores * 0.25f, 0, 1);
        o.height = 0.55f - late * 0.2f - sf_smooth(0.7f, 0.95f, pores) * 0.15f;
        o.accent = sf_smooth(0.86f, 0.98f, sc_noise3p(x * 3, y * 0.3f, 0.1f, seed + 4, period * 3) * 0.5f + 0.5f) * 0.6f;
        o.rough = rough * (0.9f + late * 0.15f);
        break;
    }
    case SF_METAL: {
        float brushed = sc_fbm3p(x * 0.5f, y * 24, 0.3f, 3, seed, period) * 0.5f + 0.5f;
        float scratch = 0;
        for (int k = 0; k < 6; k++) { /* fine straight scratches at random angles */
            unsigned h = sc_hash(k, 0, 0, seed + 9);
            float angle = sc_unit(h) * 3.14159f, cx = sc_unit(h * 31 + 1), cy = sc_unit(h * 57 + 2);
            float du = u - cx, dv = v - cy;
            du -= roundf(du), dv -= roundf(dv);
            float across = fabsf(du * sinf(angle) - dv * cosf(angle));
            float along = fabsf(du * cosf(angle) + dv * sinf(angle));
            scratch = fmaxf(scratch, (1 - sf_smooth(0.0f, 0.0025f, across)) * (1 - sf_smooth(0.15f, 0.3f, along)));
        }
        o.t = brushed * 0.6f + n * 0.4f;
        o.height = 0.5f + (brushed - 0.5f) * 0.08f - scratch * 0.2f;
        o.accent = scratch * 0.6f;
        o.rough = rough * (0.75f + brushed * 0.35f) + scratch * 0.15f;
        break;
    }
    case SF_RUST: {
        float blotch = sf_smooth(0.48f, 0.62f, n + (sc_fbm3p(x * 3, y * 3, 0.9f, 3, seed + 5, period * 3) * 0.12f));
        float flakes = sc_fbm3p(x * 6, y * 6, 0.1f, 3, seed + 6, period * 6) * 0.5f + 0.5f;
        o.accent = blotch;
        o.t = flakes;
        o.height = 0.4f + blotch * (0.2f + flakes * 0.3f);
        o.rough = rough + (1 - rough) * blotch * 0.9f;
        o.metal = metal * (1 - blotch);
        break;
    }
    case SF_FABRIC: {
        int threads = period * 8;
        float a = u * threads, b = v * threads;
        int ia = (int)floorf(a), ib = (int)floorf(b);
        float fa = a - ia, fb = b - ib;
        bool over = ((ia + ib) & 1) == 0;
        float warp = sinf(fa * 3.14159f), weft = sinf(fb * 3.14159f);
        o.height = over ? 0.5f + 0.5f * weft * (0.6f + 0.4f * warp) : 0.5f + 0.5f * warp * (0.6f + 0.4f * weft);
        float fuzz = sc_noise3p(x * 16, y * 16, 0.3f, seed + 7, period * 16) * 0.5f + 0.5f;
        o.t = sc_clampf(n * 0.6f + fuzz * 0.3f, 0, 1);
        o.accent = (1 - o.height) * 0.6f;
        o.rough = rough;
        break;
    }
    case SF_LEATHER: {
        float f1, f2, id;
        sc_cells3p(x * 3, y * 3, 0.5f, seed + 1, period * 3, 0.95f, &f1, &f2, &id);
        float pebble = sf_smooth(0.0f, 0.25f, f2 - f1);
        o.height = pebble * 0.7f + n * 0.3f;
        o.t = sc_clampf(n * 0.9f + id * 0.2f - 0.1f, 0, 1);
        o.accent = (1 - pebble) * 0.5f;
        o.rough = rough * (0.8f + 0.3f * (1 - pebble));
        break;
    }
    case SF_SKIN: {
        float f1, f2, id;
        sc_cells3p(x * 10, y * 10, 0.5f, seed + 1, period * 10, 0.9f, &f1, &f2, &id);
        float pore = 1 - sf_smooth(0.0f, 0.12f, f1);
        float soft = sc_fbm3p(x * 0.6f, y * 0.6f, 0.4f, 3, seed + 2, period) * 0.5f + 0.5f;
        o.height = 0.6f + (n - 0.5f) * 0.25f - pore * 0.25f;
        o.t = soft;
        o.accent = sf_smooth(0.55f, 0.8f, n) * 0.5f;
        o.rough = rough * (0.9f + pore * 0.2f);
        break;
    }
    case SF_SCALES: {
        /* rows of round scales, each overlapping the row above it */
        float rows = (float)(period * 2);
        float a = u * rows, b = v * rows;
        int row = (int)floorf(b);
        float radius = 0.64f, best = -1, cx_best = 0;
        int r_best = 0;
        for (int r = row + 1; r >= row - 1 && best < 0; r--) {
            float shift = (r & 1) ? 0.5f : 0.0f;
            for (int c = -1; c <= 1; c++) {
                float cx = floorf(a - shift) + (float)c + 0.5f + shift;
                float dx = a - cx, dy = b - (float)r;
                float d = sqrtf(dx * dx + dy * dy);
                if (d < radius && (best < 0 || d < best)) {
                    best = d;
                    cx_best = cx;
                    r_best = r;
                }
            }
        }
        if (best < 0)
            best = radius;
        float k = best / radius;
        int column = (int)floorf(cx_best);
        int wrap = (int)rows;
        float shade = sc_unit(sc_hash(((column % wrap) + wrap) % wrap, ((r_best % wrap) + wrap) % wrap, 0, seed));
        o.height = sqrtf(fmaxf(1 - k * k, 0)) * 0.8f + n * 0.2f;
        o.t = sc_clampf(shade * 0.6f + n * 0.4f, 0, 1);
        o.accent = sf_smooth(0.72f, 1.0f, k) * 0.85f;
        o.rough = rough * (0.85f + k * 0.25f);
        break;
    }
    case SF_BARK: {
        float ridge = 1 - fabsf(sc_fbm3p(x * 3, y * 0.6f, 0.5f, 5, seed, period * 3) * 2);
        ridge = powf(sc_clampf(ridge, 0, 1), 2.5f);
        float fine = sc_fbm3p(x * 8, y * 2, 0.8f, 3, seed + 3, period * 8) * 0.5f + 0.5f;
        o.height = ridge * 0.8f + fine * 0.2f;
        o.t = sc_clampf(ridge * 0.6f + fine * 0.4f, 0, 1);
        o.accent = 1 - sf_smooth(0.1f, 0.45f, ridge);
        o.rough = rough;
        break;
    }
    case SF_BRICK:
    case SF_TILES: {
        bool brick = kind == SF_BRICK;
        int across = brick ? period * 2 : period * 2, down = brick ? period * 4 : period * 2;
        float b = v * down;
        int row = (int)floorf(b);
        float a = u * across + (brick && (row & 1) ? 0.5f : 0.0f);
        int column = (int)floorf(a);
        float fa = a - column, fb = b - row;
        float mortar_w = brick ? 0.06f : 0.04f;
        float ex = fminf(fa, 1 - fa) * (brick ? 1.0f : 1.0f), ey = fminf(fb, 1 - fb) * (brick ? (float)across / down * 2 : 1.0f);
        float edge = fminf(ex, ey * (brick ? 0.5f : 1.0f));
        float mortar = 1 - sf_smooth(mortar_w * 0.5f, mortar_w * 1.4f, edge);
        float id = sc_unit(sc_hash(((column % across) + across) % across, row % down, 0, seed));
        float bevel = sf_smooth(0.0f, mortar_w * 3, edge);
        o.height = (1 - mortar) * (0.6f + 0.25f * bevel + 0.15f * n);
        o.t = sc_clampf(id * 0.7f + n * 0.5f - 0.1f, 0, 1);
        o.accent = mortar;
        o.rough = rough * (1 - 0.15f * (1 - mortar));
        break;
    }
    case SF_GROUND: {
        float f1, f2, id;
        sc_cells3p(x * 5, y * 5, 0.5f, seed + 1, period * 5, 1.0f, &f1, &f2, &id);
        float pebble = id > 0.9f ? 1 - sf_smooth(0.1f, 0.26f, f1) : 0;
        float clumps = sc_fbm3p(x * 0.5f, y * 0.5f, 0.2f, 4, seed + 2, period) * 0.5f + 0.5f;
        o.height = n * 0.5f + pebble * 0.5f;
        o.t = sf_smooth(0.35f, 0.7f, clumps);
        o.accent = pebble;
        o.rough = rough * (1 - pebble * 0.2f);
        break;
    }
    case SF_PLASTER:
        o.height = n * 0.6f + (sc_noise3p(x * 12, y * 12, 0.5f, seed + 1, period * 12) * 0.5f + 0.5f) * 0.2f;
        o.t = n;
        o.accent = sf_smooth(0.62f, 0.75f, sc_fbm3p(x * 0.7f, y * 0.7f, 0.9f, 4, seed + 3, period) * 0.5f + 0.5f) * 0.5f;
        o.rough = rough;
        break;
    case SF_MARBLE: {
        float warp = sc_fbm3p(x, y, 0.3f, 5, seed, period) * 3;
        float vein = 1 - fabsf(sinf((x + y * 0.5f + warp) * 3.14159f));
        vein = powf(vein, 12);
        o.height = 0.5f - vein * 0.05f;
        o.t = n;
        o.accent = vein;
        o.rough = rough * (1 + vein * 0.5f);
        break;
    }
    case SF_SAND: {
        float wave = sinf((y * 3 + sc_fbm3p(x * 0.7f, y * 0.7f, 0.1f, 3, seed, period) * 1.8f) * 6.2832f);
        float grain = sc_noise3p(x * 30, y * 30, 0.3f, seed + 1, period * 30) * 0.5f + 0.5f;
        o.height = wave * 0.25f + 0.5f + grain * 0.1f;
        o.t = n * 0.7f + grain * 0.3f;
        o.accent = sf_smooth(0.75f, 0.95f, grain) * 0.4f;
        o.rough = rough;
        break;
    }
    case SF_PLASTIC:
        o.height = 0.5f + (n - 0.5f) * 0.04f;
        o.t = n * 0.3f;
        o.accent = 0;
        o.rough = rough * (0.92f + n * 0.16f);
        break;
    case SF_FUR: {
        /* short strands lying along v in clumps, light at the tips and dark at the roots */
        float clump = sc_fbm3p(x * 1.5f, y * 1.5f, 0.4f, 3, seed + 2, period * 2);
        float strand = sc_noise3p(x * 24 + clump * 3, y * 2.5f, 0.6f, seed, period * 24) * 0.5f + 0.5f;
        float fine = sc_noise3p(x * 60, y * 5, 0.2f, seed + 5, period * 60) * 0.5f + 0.5f;
        float hair = sc_clampf(strand * 0.65f + fine * 0.35f, 0, 1);
        o.height = hair;
        o.t = sc_clampf(hair * 0.8f + (clump * 0.5f + 0.5f) * 0.3f - 0.1f, 0, 1);
        o.accent = sf_smooth(0.45f, 0.1f, hair) * 0.7f;
        o.rough = rough;
        break;
    }
    default:
        break;
    }
    return o;
}
